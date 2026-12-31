# STM32CubeU3 firmware for the STM32U385 (NUCLEO-U385RG-Q), with CMake.
#
# In a project's CMakeLists.txt:
#
#   cmake_minimum_required(VERSION 3.22)
#   project(hello C ASM)
#   include($ENV{STM32U3_CMAKE}/stm32u3.cmake)
#   stm32u3_firmware(hello
#     SOURCES Src/main.c Src/stm32u3xx_it.c Src/stm32u3xx_hal_msp.c
#     INCLUDES Inc)
#
# and build it with `stm32u3-build <project folder>`, which passes the toolchain
# file and writes hello.elf, hello.hex, hello.bin and hello.map.
#
# stm32u3_firmware(<name>
#     SOURCES ...         the project's .c/.cpp/.s/.S files
#     [INCLUDES ...]      include folders (Inc/, Core/Inc/ ... are not added for you)
#     [DEFINES ...]       extra compile definitions
#     [LINKER_SCRIPT f]   default: CMSIS's STM32U385xx_FLASH.ld (1 MB flash, 192 + 64 kB RAM)
#     [BSP]               add the NUCLEO-64 BSP (stm32u3xx_nucleo.c: BSP_LED_*, BSP_PB_*, BSP_COM_*)
#     [GFX01M2]           add the display shield's driver (gfx01m2.h: LCD, joystick, NOR flash)
#     [THREADX]           add ThreadX (common + Cortex-M33 GNU port, non-secure)
#     [CMSIS_RTOS2]       add the CMSIS-RTOS2 wrapper over ThreadX (implies THREADX)
#     [USBX]              add USBX, device side (core, device classes, ST's USB device controller driver)
#     [LL]                define USE_FULL_LL_DRIVER, for LL init functions
#     [NO_HAL])           do not compile or link the HAL/LL drivers
#
# Added for you unless the project has its own (matched by file name in SOURCES):
#   startup_*.s           -> CMSIS gcc startup_stm32u385xx.s
#   system_stm32u3xx.c    -> CMSIS system_stm32u3xx.c
#   syscalls.c, sysmem.c  -> ST's newlib stubs: _write() sends each byte to
#                            __io_putchar(), which your code must define to reach a UART
#   stm32u3xx_hal_conf.h  -> the NUCLEO-U385RG-Q template's (all modules on), when no INCLUDES folder has one
#   stm32u3xx_nucleo_conf.h (BSP) -> the NUCLEO-U385RG-Q template's

if(NOT DEFINED ENV{STM32CUBEU3} AND NOT DEFINED STM32CUBEU3)
  set(STM32CUBEU3 /opt/st/STM32CubeU3)
elseif(NOT DEFINED STM32CUBEU3)
  set(STM32CUBEU3 $ENV{STM32CUBEU3})
endif()
set(STM32U3_SUPPORT ${CMAKE_CURRENT_LIST_DIR}/support)

set(_CMSIS_DEV ${STM32CUBEU3}/Drivers/CMSIS/Device/ST/STM32U3xx)
set(_HAL ${STM32CUBEU3}/Drivers/STM32U3xx_HAL_Driver)
set(_BSP ${STM32CUBEU3}/Drivers/BSP/STM32U3xx_Nucleo)
set(_TX ${STM32CUBEU3}/Middlewares/ST/threadx)

function(stm32u3_firmware name)
  cmake_parse_arguments(F "BSP;GFX01M2;THREADX;CMSIS_RTOS2;USBX;LL;NO_HAL" "LINKER_SCRIPT" "SOURCES;INCLUDES;DEFINES" ${ARGN})
  if(F_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "stm32u3_firmware(${name}): unknown arguments ${F_UNPARSED_ARGUMENTS}")
  endif()
  if(NOT F_SOURCES)
    message(FATAL_ERROR "stm32u3_firmware(${name}): no SOURCES")
  endif()
  if(F_CMSIS_RTOS2)
    set(F_THREADX ON)
  endif()

  set(srcs ${F_SOURCES})
  set(names "")
  foreach(s IN LISTS F_SOURCES)
    get_filename_component(n ${s} NAME)
    list(APPEND names ${n})
  endforeach()
  list(FILTER names INCLUDE REGEX "^startup_.*\\.[sS]$")
  if(NOT names)
    list(APPEND srcs ${_CMSIS_DEV}/Source/Templates/gcc/startup_stm32u385xx.s)
  endif()
  foreach(f system_stm32u3xx.c syscalls.c sysmem.c)
    set(have OFF)
    foreach(s IN LISTS F_SOURCES)
      get_filename_component(n ${s} NAME)
      if(n STREQUAL f)
        set(have ON)
      endif()
    endforeach()
    if(NOT have)
      if(f STREQUAL "system_stm32u3xx.c")
        list(APPEND srcs ${_CMSIS_DEV}/Source/Templates/system_stm32u3xx.c)
      else()
        list(APPEND srcs ${STM32U3_SUPPORT}/${f})
      endif()
    endif()
  endforeach()

  # the project's include folders, then the fallback configuration headers
  set(incs "")
  foreach(i IN LISTS F_INCLUDES)
    get_filename_component(a ${i} ABSOLUTE BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
    list(APPEND incs ${a})
  endforeach()
  set(have_conf OFF)
  foreach(i IN LISTS incs)
    if(EXISTS ${i}/stm32u3xx_hal_conf.h)
      set(have_conf ON)
    endif()
  endforeach()
  if(NOT have_conf)
    list(APPEND incs ${STM32U3_SUPPORT}/conf)
  elseif(F_BSP)
    list(APPEND incs ${STM32U3_SUPPORT}/conf_bsp)   # stm32u3xx_nucleo_conf.h only, after the project's
  endif()
  list(APPEND incs
    ${_CMSIS_DEV}/Include
    ${STM32CUBEU3}/Drivers/CMSIS/Include
    ${_HAL}/Inc
    ${_HAL}/Inc/Legacy)

  set(defs STM32U385xx USE_HAL_DRIVER USE_NUCLEO_64 ${F_DEFINES})
  if(F_LL)
    list(APPEND defs USE_FULL_LL_DRIVER)
  endif()

  if(NOT F_NO_HAL)
    file(GLOB hal_srcs ${_HAL}/Src/*.c)
    list(FILTER hal_srcs EXCLUDE REGEX "_template\\.c$")
    list(APPEND srcs ${hal_srcs})
  endif()
  if(F_BSP)
    list(APPEND srcs ${_BSP}/stm32u3xx_nucleo.c)
    list(APPEND incs ${_BSP})
  endif()
  if(F_GFX01M2)
    list(APPEND srcs ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gfx01m2/gfx01m2.c)
    list(APPEND incs ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gfx01m2)
  endif()
  if(F_THREADX)
    file(GLOB tx_srcs ${_TX}/common/src/*.c)
    foreach(p tx_thread_context_restore tx_thread_context_save tx_thread_interrupt_control
              tx_thread_interrupt_disable tx_thread_interrupt_restore tx_thread_schedule
              tx_thread_stack_build tx_thread_system_return tx_timer_interrupt)
      list(APPEND tx_srcs ${_TX}/ports/cortex_m33/gnu/src/${p}.S)
    endforeach()
    list(APPEND srcs ${tx_srcs})
    list(APPEND incs ${_TX}/common/inc ${_TX}/ports/cortex_m33/gnu/inc)
    list(APPEND defs TX_SINGLE_MODE_NON_SECURE=1)
    foreach(i IN LISTS incs)
      if(EXISTS ${i}/tx_user.h)
        list(APPEND defs TX_INCLUDE_USER_DEFINE_FILE)
        break()
      endif()
    endforeach()
  endif()
  if(F_CMSIS_RTOS2)
    list(APPEND srcs ${STM32CUBEU3}/Middlewares/ST/cmsis_rtos_threadx/cmsis_os2.c)
    list(APPEND incs ${STM32CUBEU3}/Middlewares/ST/cmsis_rtos_threadx ${STM32CUBEU3}/Drivers/CMSIS/RTOS2/Include)
  endif()

  if(F_USBX)
    set(_ux ${STM32CUBEU3}/Middlewares/ST/usbx)
    file(GLOB ux_srcs ${_ux}/common/core/src/ux_device_stack_*.c ${_ux}/common/core/src/ux_system_*.c
      ${_ux}/common/core/src/ux_utility_*.c ${_ux}/common/core/src/ux_trace_*.c
      ${_ux}/common/usbx_device_classes/src/*.c ${_ux}/common/usbx_stm32_device_controllers/*.c)
    list(FILTER ux_srcs EXCLUDE REGEX "class_(cdc_ecm|rndis)_")   # network classes: they need NetX Duo
    list(APPEND srcs ${ux_srcs})
    list(APPEND incs ${_ux}/common/core/inc ${_ux}/ports/generic/inc ${_ux}/common/usbx_device_classes/inc
      ${_ux}/common/usbx_stm32_device_controllers)
    foreach(i IN LISTS incs)
      if(EXISTS ${i}/ux_user.h)
        list(APPEND defs UX_INCLUDE_USER_DEFINE_FILE)
        break()
      endif()
    endforeach()
  endif()

  set(ld ${F_LINKER_SCRIPT})
  if(NOT ld)
    set(ld ${_CMSIS_DEV}/Source/Templates/gcc/linker/STM32U385xx_FLASH.ld)
  endif()
  get_filename_component(ld ${ld} ABSOLUTE BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

  add_executable(${name} ${srcs})
  set_target_properties(${name} PROPERTIES SUFFIX .elf)
  target_include_directories(${name} PRIVATE ${incs})
  target_compile_definitions(${name} PRIVATE ${defs})
  target_link_options(${name} PRIVATE -T${ld} -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${name}.map,--cref
                      -Wl,--print-memory-usage -Wl,--no-warn-rwx-segments)
  target_link_libraries(${name} PRIVATE -Wl,--start-group c m -Wl,--end-group)
  set_property(TARGET ${name} APPEND PROPERTY LINK_DEPENDS ${ld})
  add_custom_command(TARGET ${name} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${name}> ${CMAKE_CURRENT_BINARY_DIR}/${name}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${name}> ${CMAKE_CURRENT_BINARY_DIR}/${name}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${name}>
    VERBATIM)
endfunction()
