// Copyright 2024-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>

static const uint32_t n_bit_tests[][2] = {
  {1, 1}, //CRC-1
  {3, 0x6}, //CRC-3-GSM
  {4, 0xc}, //CRC-4-ITU
  {5, 0x12}, //CRC-5-EPC
  {5, 0x15}, //CRC-5-ITU
  {5, 0x14}, //CRC-5-USB
  {6, 0x39}, //CRC-6-CDMA2000-A
  {6, 0x38}, //CRC-6-CDMA2000-B
  {6, 0x26}, //CRC-6-DARC
  {6, 0x3d}, //CRC-6-GSM
  {6, 0x30}, //CRC-6-ITU
  {7, 0x48}, //CRC-7
  {7, 0x53}, //CRC-7-MVB
  {8, 0xab}, //CRC-8
  {8, 0xf4}, //CRC-8-AUTOSAR
  {8, 0xe5}, //CRC-8-Bluetooth
  {8, 0xe0}, //CRC-8-CCITT
  {8, 0x8c}, //CRC-8-Dallas/Maxim
  {8, 0x9c}, //CRC-8-DARC
  {8, 0x92}, //CRC-8-GSM-B
  {8, 0xb8}, //CRC-8-SAE J1850
  {8, 0xd9}, //CRC-8-WCDMA
  {10, 0x331}, //CRC-10
  {10, 0x26f}, //CRC-10-CDMA2000
  {10, 0x2ba}, //CRC-10-GSM
  {11, 0x50e}, //CRC-11
  {12, 0xf01}, //CRC-12
  {16, 0xa001} //CRC-16-USB
};

uint32_t bitrev(uint32_t x) {
    x = (((x & 0xaaaaaaaa) >> 1) | ((x & 0x55555555) << 1));
    x = (((x & 0xcccccccc) >> 2) | ((x & 0x33333333) << 2));
    x = (((x & 0xf0f0f0f0) >> 4) | ((x & 0x0f0f0f0f) << 4));
    x = (((x & 0xff00ff00) >> 8) | ((x & 0x00ff00ff) << 8));
    return((x >> 16) | (x << 16));
}

uint32_t crc32_ref(size_t len, const uint8_t *data, uint32_t init,
                   uint32_t final_xor, uint32_t poly)
{
  uint32_t crc = init;
  for (size_t i = 0; i < len; i++) {
    uint32_t val = (crc ^ data[i]) & 0xff;
    for (int bit = 0; bit < 8; bit++)
      val = (val & 1) ? (val >> 1) ^ poly : val >> 1;
    crc = val ^ (crc >> 8);
  }
  return crc ^ final_xor;
}

uint32_t crc_xcore(uint32_t crc, uint32_t data, uint32_t poly,
                   unsigned bit_count)
{
  for (unsigned i = 0; i < bit_count; i++) {
    uint32_t feedback = crc & 1;
    crc = ((data & 1) << 31) | (crc >> 1);
    if (feedback)
      crc ^= poly;
    data >>= 1;
  }
  return crc;
}

uint32_t crc32_asm(uint32_t crc, uint32_t data, uint32_t poly){
  return crc_xcore(crc, data, poly, 32);
}

uint32_t crc8_asm(uint32_t crc, uint32_t data, uint32_t poly){
  return crc_xcore(crc, data, poly, 8);
}

uint32_t crcn_asm(uint32_t crc, uint32_t data, uint32_t poly, unsigned n)
{
  return crc_xcore(crc, data, poly, n);
}

uint32_t crcn(uint32_t crc, uint32_t data, uint32_t poly, unsigned n)
{
  if (n == 0)
    return crc;
  if (n < 32) {
    uint32_t shifted_crc = crc << (32 - n);
    uint32_t shifted_data = crc >> n | (data << (32 - n));
    return crc32_asm(shifted_crc, shifted_data, poly);
  } else {
    return crc32_asm(crc, data, poly);
  }
}

#define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))

uint32_t crc32_rev(uint32_t data, uint32_t crc, uint32_t poly)
{
  assert(poly >> 31); // Only works if the most significant bit of poly is set.
  crc = bitrev(crc ^ data);
  crc = crc32_asm(crc, 0, bitrev((poly << 1) | 1));
  return bitrev(crc);
}

uint32_t make_magic_number(uint32_t poly)
{
  return crc32_rev(UINT32_MAX, 0, poly);
}

void check_magic_number(uint32_t poly, uint32_t magic)
{
  assert(crc32_asm(magic, 0, poly) == UINT32_MAX);
}

#define ETHERNET_POLY 0xEDB88320
#define ETHERNET_INITIAL_VALUE 0xffffffff
#define ETHERNET_FINAL_XOR 0xffffffff

void test_ethernet_rx(void)
{
  uint8_t data[20];
  for (size_t i = 0; i < sizeof(data); i++)
    data[i] = rand();

  const uint8_t zero[4] = {0};
  uint32_t zero_crc = crc32_ref(sizeof(zero), zero,
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR, ETHERNET_POLY);

  // Append the FCS in wire order (least significant byte first on XCORE).
  uint32_t crc = crc32_ref(sizeof(data), data,
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR, ETHERNET_POLY);
  uint8_t data_with_crc[sizeof(data) + sizeof(crc)];
  memcpy(data_with_crc, data, sizeof(data));
  memcpy(data_with_crc + sizeof(data), &crc, sizeof(crc));

  // The reference CRC over the data and FCS equals the CRC of four zero bytes.
  uint32_t crc_spec = crc32_ref(sizeof(data_with_crc), data_with_crc,
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR, ETHERNET_POLY);
  assert(crc_spec == zero_crc);

  uint32_t residual = make_magic_number(ETHERNET_POLY);
  check_magic_number(ETHERNET_POLY, residual);
  for (size_t i = 0; i < sizeof(data_with_crc); i += sizeof(uint32_t)) {
    uint32_t word;
    memcpy(&word, data_with_crc + i, sizeof(word));
    residual = crc32_asm(residual, word, ETHERNET_POLY);
  }
  assert(residual == UINT32_MAX);
}

void test_ethernet_tx(void)
{
  uint8_t data[20];
  for (size_t i = 0; i < sizeof(data); i++)
    data[i] = rand();

  uint32_t specification_crc = crc32_ref(sizeof(data), data,
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR, ETHERNET_POLY);
  uint32_t word;
  memcpy(&word, data, sizeof(word));
  uint32_t xmos_crc = ETHERNET_INITIAL_VALUE ^ word;
  for (size_t i = sizeof(word); i < sizeof(data); i += sizeof(word)) {
    memcpy(&word, data + i, sizeof(word));
    xmos_crc = crc32_asm(xmos_crc, word, ETHERNET_POLY);
  }
  xmos_crc = crc32_asm(xmos_crc, ETHERNET_FINAL_XOR, ETHERNET_POLY);
  assert(specification_crc == xmos_crc);
}

void test_crcn(void)
{
  for (unsigned n = 0; n <= 32; n++) {
    uint32_t data = rand(), crc = rand();
    uint32_t a = crcn(crc, data, ETHERNET_POLY, n);
    uint32_t b = crcn_asm(crc, data, ETHERNET_POLY, n);
    assert(a == b);
  }
}

static uint32_t crc_short(const uint8_t *data, size_t len, uint32_t init,
                          uint32_t final_xor, uint32_t poly)
{
  uint32_t crc = 0;
  for (size_t i = 0; i < len; i++) {
    crc = crc8_asm(crc, data[i] ^ (init & 0xff), poly);
    init >>= 8;
  }
  // Include any initial bits left over when the message is shorter than the CRC.
  return crc32_asm(crc, init ^ final_xor, poly);
}

void test_n_bit_poly(void)
{
  for (size_t idx = 0; idx < ARRAY_SIZE(n_bit_tests); idx++) {
    uint32_t poly = n_bit_tests[idx][1];
    uint32_t poly_len = n_bit_tests[idx][0];

    uint8_t data[48];
    for (size_t i = 0; i < sizeof(data); i++)
      data[i] = rand();

    uint32_t mask = (1u << poly_len) - 1;
    uint32_t init = rand() & mask;
    uint32_t final_xor = rand() & mask;

    const size_t lengths[] = {0, 1, sizeof(data)};
    for (size_t i = 0; i < ARRAY_SIZE(lengths); i++) {
      size_t len = lengths[i];
      uint32_t spec_crc = crc32_ref(len, data, init, final_xor, poly);
      assert(crc_short(data, len, init, final_xor, poly) == spec_crc);
    }
  }
}

static uint16_t usb_crc16_raw(const uint8_t *data, size_t len)
{
  const uint32_t poly = 0xa001;
  uint32_t crc = 0xf335;
  for (size_t i = 0; i < len; i++)
    crc = crc8_asm(crc, data[i], poly);
  return crc32_asm(crc, 0, poly);
}

static uint16_t usb_crc16(const uint8_t *payload, size_t len)
{
  return usb_crc16_raw(payload, len) ^ 0xffff;
}

static void test_usb_crc16(void)
{
  const uint8_t check[] = "123456789";
  assert(usb_crc16(check, sizeof(check) - 1) == 0xb4c8);
  assert(usb_crc16(NULL, 0) == 0);

  uint8_t packet[64 + 2]; // Payload followed by the two CRC bytes.
  for (size_t len = 0; len <= sizeof(packet) - 2; len++) {
    for (size_t i = 0; i < len; i++)
      packet[i] = i;
    uint32_t expected = crc32_ref(len, packet, 0xffff, 0xffff, 0xa001);
    assert(usb_crc16(packet, len) == expected);

    packet[len] = expected & 0xff;
    packet[len + 1] = expected >> 8;
    assert(usb_crc16_raw(packet, len + 2) == 0xb001);
    packet[len] ^= 1;
    assert(usb_crc16_raw(packet, len + 2) != 0xb001);
  }
}

int main(void)
{
  srand(time(NULL));
  test_usb_crc16();
  for (int i = 0; i < 16; i++) {
    test_crcn();
    test_n_bit_poly();
    test_ethernet_rx();
    test_ethernet_tx();
  }
  return 0;
}
