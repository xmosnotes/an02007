cmake_minimum_required(VERSION 3.21)
include($ENV{XMOS_CMAKE_PATH}/xcommon.cmake)
project(app_an02007)

set(APP_HW_TARGET       XCORE-AI-EXPLORER)

set(APP_COMPILER_FLAGS          -O2
                                -g)

XMOS_REGISTER_APP()
