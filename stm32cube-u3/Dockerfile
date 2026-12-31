# syntax=docker/dockerfile:1.7
#
# STM32CubeU3 image for STM32U385 firmware, built headless with CMake and the
# Arm GNU Toolchain: the agent box and the grader box of a task for the ST
# NUCLEO-U385RG-Q (STM32U385RGT6Q, Cortex-M33, 1 MB flash, 256 kB RAM).
#   SDK     : STM32CubeU3 1.5.0: CMSIS, the HAL and LL drivers, the NUCLEO BSP,
#             ThreadX + its CMSIS-RTOS2 wrapper, USBX (device side), and the
#             NUCLEO-U385RG-Q examples and applications (STM32CubeIDE layout)
#   Tools   : Arm GNU Toolchain 14.3.Rel1 (Armv8-M libraries only), CMake,
#             Ninja, and stm32u3-build, which builds a project folder for the
#             board, either a CMakeLists.txt that calls stm32u3_firmware() or
#             an ST example folder as it is
#   Arches  : linux/arm64 and linux/amd64
#
# STM32CubeU3 comes from ST's GitHub repository at its v1.5.0 tag, with the
# driver and middleware submodules at the commits that tag pins; the compiler
# from developer.arm.com. Each file is checked against its sha256.
#
# Not in it: STM32CubeMX and STM32CubeProgrammer (ST serves them behind a
# login), and no debug probe tools: the bench that flashes the kit has its own
# (probe-rs). Nothing here needs the internet at run time.
#
# Build (native): docker build -t stm32cube-u3 .

# Declared once, before any stage: the publish workflow reads the version tag from this line
ARG STM32CUBEU3_VERSION=1.5.0

FROM ubuntu:24.04 AS fetch

ARG TARGETARCH
ARG STM32CUBEU3_VERSION
ARG ARM_GCC_VERSION=14.3.rel1

ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl xz-utils \
    && rm -rf /var/lib/apt/lists/*

# get URL SHA256 FILE: download and check one file
RUN printf '#!/bin/sh\nset -eu\ncurl -fsSL --retry 5 -o "$3" "$1"\necho "$2  $3" | sha256sum -c -\n' > /usr/local/bin/get \
    && chmod +x /usr/local/bin/get

# Arm GNU Toolchain, per host architecture
RUN set -eux; \
    U=https://developer.arm.com/-/media/Files/downloads/gnu/${ARM_GCC_VERSION}/binrel; \
    case "$TARGETARCH" in \
      amd64) get $U/arm-gnu-toolchain-${ARM_GCC_VERSION}-x86_64-arm-none-eabi.tar.xz 8f6903f8ceb084d9227b9ef991490413014d991874a1e34074443c2a72b14dbd gcc.tar.xz ;; \
      arm64) get $U/arm-gnu-toolchain-${ARM_GCC_VERSION}-aarch64-arm-none-eabi.tar.xz 2d465847eb1d05f876270494f51034de9ace9abe87a4222d079f3360240184d3 gcc.tar.xz ;; \
      *) echo "Unsupported TARGETARCH: $TARGETARCH" >&2; exit 1 ;; \
    esac; \
    mkdir -p /opt/st/gcc; \
    tar -xJf gcc.tar.xz --strip-components=1 -C /opt/st/gcc; \
    rm gcc.tar.xz; \
    cd /opt/st/gcc; \
    # the STM32U3 is a Cortex-M33: of the multilibs, only Armv8-M Mainline's
    for d in arm-none-eabi/lib/thumb lib/gcc/arm-none-eabi/*/thumb; do \
      find "$d" -mindepth 1 -maxdepth 1 -type d ! -name 'v8-m.main*' -exec rm -rf {} +; \
    done; \
    rm -rf arm-none-eabi/lib/arm lib/gcc/arm-none-eabi/*/arm share/doc share/info share/man share/gdb \
           bin/arm-none-eabi-gdb* bin/arm-none-eabi-lto-dump libexec/gcc/arm-none-eabi/*/f951 \
           arm-none-eabi/include/c++/*/experimental lib/python* include/gdb

# STM32CubeU3 and the submodules it needs, at the commits v1.5.0 pins
#   sub PATH REPO COMMIT SHA256: fetch one submodule into the tree
RUN set -eux; \
    get https://github.com/STMicroelectronics/STM32CubeU3/archive/refs/tags/v${STM32CUBEU3_VERSION}.tar.gz \
        4e42d344e59ecd344704f7c8badfd00b28ec7354f559d94e98ab20212ab7ba75 cube.tgz; \
    mkdir -p /opt/st/STM32CubeU3; \
    tar -xzf cube.tgz --strip-components=1 -C /opt/st/STM32CubeU3; \
    rm cube.tgz; \
    cd /opt/st/STM32CubeU3; \
    sub() { get https://github.com/STMicroelectronics/$2/archive/$3.tar.gz $4 s.tgz; \
            rm -rf "$1"; mkdir -p "$1"; tar -xzf s.tgz --strip-components=1 -C "$1"; rm s.tgz; }; \
    sub Drivers/CMSIS/Device/ST/STM32U3xx    cmsis-device-u3        983005624324120b468c7302262c5b3a9a2583d2 bdcbc377ca5b6bcf983a8dfd1ce2c33e79b0935f8f0e6b957da4c0ca65cdbf96; \
    sub Drivers/STM32U3xx_HAL_Driver         stm32u3xx-hal-driver   79cd327be48266ab1b418a6ffcc2b8cb448071ca 35abd62e6e5cdd8d6bfb3290aa7f304e437d397370b863501a47ce3b7be4e18c; \
    sub Drivers/BSP/STM32U3xx_Nucleo         stm32u3xx-nucleo-bsp   4c0da5a4c57587d41a5695a962ae3d20e70d4c92 d748cc1681a8c852c4277b8b2329865d2a00f1e4a3b8fbd953f80881d32a822f; \
    sub Middlewares/ST/threadx               stm32-mw-threadx       b44bdbbbb5a9e4fb56728d2932236564c89db29a c0acdc5bf511d7b9a13d7290fd23e97e6fb42592e031eeb499979d3a7bd79c80; \
    sub Middlewares/ST/cmsis_rtos_threadx    stm32-mw-cmsis-rtos-tx 3b0b28a45c6eca4daaf6d640fefaa7a67aeead54 90f593517f0d178fd1a197eb4e2c431c1faa290cf3db37a682c05a0161535d55; \
    sub Middlewares/ST/usbx                  stm32-mw-usbx          dcba033e942491c395bf3539305448063e0d7b08 5efc4fa2d3626aa5eeaa9fa2da02c0ac36352c5b02bd98b58e0b7027a1e36635; \
    # only the NUCLEO-U385RG-Q's projects, without their IAR/Keil copies, the TrustZone
    # ones (they need option bytes the bench never changes), the root-of-trust and mbedTLS ones
    find Projects -mindepth 1 -maxdepth 1 ! -name NUCLEO-U385RG-Q -exec rm -rf {} +; \
    find Projects -type d \( -name EWARM -o -name MDK-ARM -o -name '*_TrustZone' -o -name 'TrustZoneEnabled*' \) -prune -exec rm -rf {} +; \
    P=Projects/NUCLEO-U385RG-Q; \
    rm -rf $P/ROT_Provisioning $P/Templates/ROT $P/Applications/ROT $P/Applications/OpenBootloader $P/Applications/FileX $P/Applications/MbedTLS_* $P/Applications/USBX/Ux_Host_*; \
    # other boards' BSPs, middleware without its submodule, CMSIS parts for other cores
    find Drivers/BSP -mindepth 1 -maxdepth 1 ! -name STM32U3xx_Nucleo -exec rm -rf {} +; \
    find Middlewares/ST -mindepth 1 -maxdepth 1 ! -name threadx ! -name cmsis_rtos_threadx ! -name usbx -exec rm -rf {} +; \
    rm -rf Middlewares/Third_Party Utilities Documentations _htmresc \
           Drivers/CMSIS/DSP Drivers/CMSIS/NN Drivers/CMSIS/Core_A Drivers/CMSIS/DAP Drivers/CMSIS/Documentation; \
    find Middlewares/ST/threadx/ports -mindepth 1 -maxdepth 1 ! -name cortex_m33 -exec rm -rf {} +; \
    rm -rf Middlewares/ST/threadx/docs Middlewares/ST/threadx/samples Middlewares/ST/threadx/test Middlewares/ST/threadx/utility \
           Middlewares/ST/usbx/docs Middlewares/ST/usbx/samples Middlewares/ST/usbx/test \
           Middlewares/ST/usbx/common/usbx_pictbridge Middlewares/ST/usbx/common/usbx_host_* \
           Middlewares/ST/usbx/common/usbx_stm32_host_controllers; \
    find . \( -name '*.chm' -o -name '*.pdf' -o -name '_htmresc' \) -prune -exec rm -rf {} +; \
    # the fallbacks stm32u3_firmware() adds: ST's newlib stubs and the template's config headers
    mkdir -p /opt/st/cmake/support/conf /opt/st/cmake/support/conf_bsp; \
    T=$P/Templates/TrustZoneDisabled; \
    cp $T/STM32CubeIDE/Application/User/syscalls.c $T/STM32CubeIDE/Application/User/sysmem.c /opt/st/cmake/support/; \
    cp $T/Inc/stm32u3xx_hal_conf.h $T/Inc/stm32u3xx_nucleo_conf.h /opt/st/cmake/support/conf/; \
    cp $T/Inc/stm32u3xx_nucleo_conf.h /opt/st/cmake/support/conf_bsp/; \
    # ST's template leaves most HAL modules commented out: turn them all on
    sed -i -E 's@^/\*(#define HAL_[A-Z0-9]+_MODULE_ENABLED) *\*/@\1@' /opt/st/cmake/support/conf/stm32u3xx_hal_conf.h

# ---------------------------------------------------------------------------
FROM ubuntu:24.04

ARG STM32CUBEU3_VERSION

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    STM32CUBEU3=/opt/st/STM32CubeU3 \
    STM32CUBEU3_VERSION=${STM32CUBEU3_VERSION} \
    STM32U3_CMAKE=/opt/st/cmake \
    ARM_GCC_DIR=/opt/st/gcc \
    PATH=/opt/st/gcc/bin:$PATH

# CMake and Ninja for the builds, python3-venv for a venv of your own,
# poppler-utils for datasheet PDFs
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates git make cmake ninja-build python3 python3-venv poppler-utils \
        less vim-tiny file xxd \
    && rm -rf /var/lib/apt/lists/*

COPY --from=fetch /opt/st /opt/st
COPY scripts/cmake/ /opt/st/cmake/
COPY scripts/gfx01m2/ /opt/st/gfx01m2/
COPY scripts/templates/ /opt/st/templates/
COPY --chmod=755 scripts/stm32u3-build /usr/local/bin/stm32u3-build
COPY scripts/firmware_scan.py /usr/local/lib/firmware-scan/firmware_scan.py
COPY --chmod=755 scripts/firmware-scan /usr/local/bin/firmware-scan
COPY --chmod=755 scripts/smoke-test.sh /usr/local/bin/stm32u3-smoke-test

LABEL org.opencontainers.image.title="stm32cube-u3" \
      org.opencontainers.image.description="STM32CubeU3 ${STM32CUBEU3_VERSION} + Arm GNU Toolchain 14.3.Rel1 + CMake for the NUCLEO-U385RG-Q (STM32U385)"

WORKDIR /workdir
CMD ["/bin/bash"]
