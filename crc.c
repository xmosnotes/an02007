#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>

#define ETHERNET_POLY 0xEDB88320
#define ETHERNET_INITIAL_VALUE 0xffffffff
#define ETHERNET_FINAL_XOR 0xffffffff

uint32_t bitrev(uint32_t x) {
    x = (((x & 0xaaaaaaaa) >> 1) | ((x & 0x55555555) << 1));
    x = (((x & 0xcccccccc) >> 2) | ((x & 0x33333333) << 2));
    x = (((x & 0xf0f0f0f0) >> 4) | ((x & 0x0f0f0f0f) << 4));
    x = (((x & 0xff00ff00) >> 8) | ((x & 0x00ff00ff) << 8));
    return((x >> 16) | (x << 16));
}

uint32_t crc32(uint32_t len, uint8_t *buf, uint32_t init, uint32_t final_xor){
    uint32_t val, crc = init;
    while(len--){
        val = (crc^*buf++)&0xff;
        for(int i=0; i < 8; i++)
            val = val & 1 ? (val>>1)^ETHERNET_POLY : val>>1;
        crc = val^crc>>8;
    }
    return crc^final_xor;
}

uint32_t crc_xcore(uint32_t crc, uint32_t data, uint32_t poly, unsigned bit_count){
    for(int i=0;i<bit_count;i++){
      if(crc&1)
        crc = (((data&1)<<31)|(crc>>1))^poly;
      else 
        crc =  ((data&1)<<31)|(crc>>1);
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
  if (n < 32){ //branch due to shift right of 32 undefined in C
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
  crc = bitrev(crc) ^ bitrev(data);;
  crc = crc32_asm(crc, 0, bitrev((poly << 1) | 1));
  return bitrev(crc);
}

uint32_t make_magic_number(uint32_t poly)
{
  // Run CRC in reverse, i.e. compute value of data[0] needed to 
  // make the CRC of the array 0.
  uint32_t data[2] = {0, ~0};
  uint32_t crc = 0;
  for (int i = ARRAY_SIZE(data) - 1; i > 0; i--)
    crc = crc32_rev(data[i], crc, poly);
  return crc;
}

void check_magic_number(uint32_t poly, uint32_t magic)
{
  // Check that CRC of the array is zero as expected.
  uint32_t data[2] = {magic, ~0};
  uint32_t crc = 0;
  for (int i = 0; i < ARRAY_SIZE(data); i++)
    crc = crc32_asm(crc, data[i], poly);
  assert(crc == 0);
}

void test_ethernet_rx(){

  const unsigned int length = 20;
  uint8_t data[length];
  for (int i=0;i<length;i++)
    data[i] = rand();

  //Generate the CRC of 00 00 00 00 from the spec.
  uint8_t zero[4] = {0, 0, 0, 0};
  uint32_t zero_crc = crc32(sizeof(zero), zero, 
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR);

  // Ingest all the data
  uint32_t crc = crc32(sizeof(data), data, 
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR); 
  // This CRC must be appended to the frame. 

  //Create a new frame as it would be recieved
  uint8_t data_with_crc[sizeof(data)+sizeof(crc)];
  memcpy(data_with_crc, data, sizeof(data));
  memcpy(data_with_crc+sizeof(data), (uint8_t*)&crc, sizeof(crc));

  // Verify that the crc we computed is correct
  uint32_t crc_spec = crc32(sizeof(data_with_crc), data_with_crc, 
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR);   
  // To be correct the CRC over all the data plus the appened CRC should 
  // be equal to the CRC of 4 bytes of zeros.
  assert(crc_spec == zero_crc);

  // The CRC32 instruction
  uint32_t residual = make_magic_number(ETHERNET_POLY);
  check_magic_number(ETHERNET_POLY, residual);
  for(int i=0;i<sizeof(data_with_crc)/sizeof(uint32_t);i++)
      residual = crc32_asm(residual, ((uint32_t*)data_with_crc)[i], ETHERNET_POLY);
  // If all is correct then the residual should be all 0xff's.
  assert(residual == ~0);
}

void test_ethernet_tx(){

  const unsigned int length = 4*5;
  uint8_t data[length];
  for (int i=0;i<length;i++)
    data[i] = rand();

  // As per the spec the CRC should be initialised with 0xffffffff
  // and should end with an xor with 0xffffffff.
  uint32_t specification_crc = crc32(sizeof(data), data, 
    ETHERNET_INITIAL_VALUE, ETHERNET_FINAL_XOR);

  //The CRC32 instruction
  uint32_t residual = 0;
  // residual = crc32_asm(residual, ~(((uint32_t*)data)[0]), ETHERNET_POLY);
  residual = ~(((uint32_t*)data)[0]);
  for(int i=1;i<sizeof(data)/sizeof(uint32_t);i++)
      residual = crc32_asm(residual, ((uint32_t*)data)[i], ETHERNET_POLY);
  uint32_t xmos_crc = crc32_asm(residual, ~0, ETHERNET_POLY);
  assert(specification_crc == xmos_crc);

}

void test_crcn(){
  for(int i=1;i<16;i++){
    uint32_t data = rand(), crc = rand();
    uint32_t a = crcn(data, crc, ETHERNET_POLY, i%32+1);
    uint32_t b = crcn_asm(data, crc, ETHERNET_POLY, i%32+1);
    assert(a == b);
  }
}

#define CRC8_POLY 0x9C

uint32_t crc8(uint32_t len, uint8_t *buf, uint32_t init, uint32_t final_xor){
    uint32_t val, crc = init;
    while(len--){
        val = (crc^*buf++)&0xff;
        for(int i=0; i < 8; i++)
            val = val & 1 ? (val>>1)^CRC8_POLY : val>>1;
        crc = val^crc>>8;
    }
    return crc^final_xor;
}

void test_sub_32_poly(){

  const unsigned int length = 4*5;
  uint8_t data[length];
  for (int i=0;i<length;i++)
    data[i] = rand();

  // As per the spec the CRC should be initialised with 0xffffffff
  // and should end with an xor with 0xffffffff.
  uint8_t spec_crc = crc8(sizeof(data), data,  0, 0);

  printf("%02x\n",spec_crc ); //this is correct

  // //The CRC32 instruction
  // uint32_t residual = 0;
  // // residual = crc32_asm(residual, ~(((uint32_t*)data)[0]), ETHERNET_POLY);
  // residual = ~data[0];
  // for(int i=1;i<sizeof(data);i++)
  //     residual = crc8_asm(residual, ((uint8_t*)data)[i], CRC8_POLY);
  // residual = crc8_asm(residual, ~0, CRC8_POLY);

  // residual = crc8_asm(residual, 0, CRC8_POLY);
  // residual = crc8_asm(residual, 0, CRC8_POLY);
  // uint8_t xmos_crc = crc8_asm(residual, 0, CRC8_POLY);

  // printf("%02x\n",xmos_crc );
  // assert(spec_crc == xmos_crc);
}

int main(){
  srand ( time(NULL) );
  for(int i=0;i<16;i++){
    test_crcn();
    test_sub_32_poly();
    test_ethernet_rx();
    test_ethernet_tx();
  }
  return 0;
}