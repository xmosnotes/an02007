AN02007 Change log
==================

UNRELEASED
----------

  * ADDED:  USB data packet CRC16 example, including zero-length payloads
  * FIXED:  CRC input bit position, ``crc8`` shift direction and polynomial alignment
  * FIXED:  Short CRC example handles messages shorter than the CRC width
    and uses the polynomial column of the test table

1.1.0
-----

  * FIXED:  Text around figure 1 had left and right swapped
  * FIXED:  Incorrect operand order in pseudo assembly

1.0.0
-----

  * Initial release
