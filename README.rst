:orphan:

############################################################
AN02007: Calculating Cyclic Redundancy Checks (CRC) on XCORE
############################################################

:vendor: XMOS
:version: 1.1.0
:scope: Example
:description: Calculating CRCs on XCORE
:category: General purpose
:keywords: Ethernet, USB
:hardware: XK-EVK-XU316

*******
Summary
*******

This application note shows how to use XCORE instructions to calculate
cyclic redundancy checks (CRCs). It explains why the starting register
value and final step can differ from a conventional software CRC.

The example in ``app_an02007/src/crc.c`` models the instructions in C and
compares the results with a reference implementation. It runs on the
XK-EVK-XU316 or in the simulator. 

********
Features
********

* Process complete words, individual bytes and partial words.
* Generate and check an Ethernet frame check sequence (FCS).
* Calculate CRC-16/USB for data packets, including empty payloads.

************
Known issues
************

* None

****************
Development repo
****************

* `AN02007 <https://www.github.com/xmosnotes/an02007>`_ (https://www.github.com/xmosnotes/an02007)

**************
Required tools
**************

* XMOS XTC Tools: 15.3.1

*********************************
Required libraries (dependencies)
*********************************

* None

*************************
Related application notes
*************************

* None

*******
Support
*******

This package is supported by XMOS Ltd. Issues can be raised against the software at
`www.xmos.com/support <https://www.xmos.com/support>`_ or using GitHub `issues <https://github.com/xmosnotes/an02007/issues>`_.
