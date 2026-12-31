cmake_minimum_required(VERSION 3.22)
project(hello C ASM)
include($ENV{STM32U3_CMAKE}/stm32u3.cmake)

# Startup, system_stm32u3xx.c, newlib stubs, the HAL and the linker script
# come from the SDK; see $STM32U3_CMAKE/stm32u3.cmake for the options.
stm32u3_firmware(hello
  SOURCES Src/main.c
  INCLUDES Inc)
