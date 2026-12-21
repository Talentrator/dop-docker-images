# syntax=docker/dockerfile:1.7
#
# Analog Devices MSDK for the MAX78002 EV Kit (MAX78002EVKIT: Cortex-M4F at up to
# 120 MHz + a RISC-V coprocessor + a CNN accelerator, 2.5 MB flash, 384 kB SRAM):
# the agent box and the grader box of a task for that kit.
#   Libraries : the MSDK's CMSIS device support, PeriphDrivers, MiscDrivers and
#               the EvKit_V1 board support, from the v2024_10 release tarball
#   Examples  : the MAX78002 examples, less the CNN ones (weight blobs, 217 MB)
#   Tools     : Arm GNU Toolchain 14.3.Rel1 for the Cortex-M4F, xPack RISC-V GCC
#               12.2.0-3 for the coprocessor, max78002-build, and the one file
#               the MSDK build needs out of its own Tools tree (Flash/flash.mk)
#   Arches    : linux/arm64 and linux/amd64
#
# Why not ADI's own installer: it lays down 6.8 GB, of which Tools/ is 5.5 GB of
# Eclipse and x86_64-only binaries - so it could not build for arm64 at all. The
# MSDK's Libraries/ and Examples/ are architecture-independent, and its build
# system takes any compiler on PATH (gcc.mk: `PREFIX ?= arm-none-eabi`, with
# TOOL_DIR optional), so the sources pair with toolchains that ship both arches.
#
# Every download comes from GitHub (Analog Devices' and xPack's release tags) or
# developer.arm.com, and is checked against its sha256.
#
# Not in it: ADI's OpenOCD (the bench flashes the kit), Eclipse, the SBT and
# bitmap tools, and the CNN examples. Nothing here needs the internet at run time.
#
# Build (native): docker build -t msdk-max78002 .

# Declared once, before any stage: the publish workflow reads the version tag from this line
ARG MSDK_VERSION=2024_10

FROM ubuntu:24.04 AS fetch

ARG TARGETARCH
ARG MSDK_VERSION
ARG ARM_GCC_VERSION=14.3.rel1
ARG RISCV_GCC_VERSION=12.2.0-3

ENV LANG=C.UTF-8 LC_ALL=C.UTF-8

RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl xz-utils \
    && rm -rf /var/lib/apt/lists/*

# get URL SHA256 FILE: download and check one file
RUN printf '#!/bin/sh\nset -eu\ncurl -fsSL --retry 5 -o "$3" "$1"\necho "$2  $3" | sha256sum -c -\n' > /usr/local/bin/get \
    && chmod +x /usr/local/bin/get

# Arm GNU Toolchain for the Cortex-M4F, per host architecture
RUN set -eux; \
    U=https://developer.arm.com/-/media/Files/downloads/gnu/${ARM_GCC_VERSION}/binrel; \
    case "$TARGETARCH" in \
      amd64) get $U/arm-gnu-toolchain-${ARM_GCC_VERSION}-x86_64-arm-none-eabi.tar.xz 8f6903f8ceb084d9227b9ef991490413014d991874a1e34074443c2a72b14dbd gcc.tar.xz ;; \
      arm64) get $U/arm-gnu-toolchain-${ARM_GCC_VERSION}-aarch64-arm-none-eabi.tar.xz 2d465847eb1d05f876270494f51034de9ace9abe87a4222d079f3360240184d3 gcc.tar.xz ;; \
      *) echo "Unsupported TARGETARCH: $TARGETARCH" >&2; exit 1 ;; \
    esac; \
    mkdir -p /opt/msdk-tools/arm-gcc; \
    tar -xJf gcc.tar.xz --strip-components=1 -C /opt/msdk-tools/arm-gcc; \
    rm gcc.tar.xz; \
    cd /opt/msdk-tools/arm-gcc; \
    # the MAX78002's application core is a Cortex-M4F: of the multilibs, only Armv7E-M's
    for d in arm-none-eabi/lib/thumb lib/gcc/arm-none-eabi/*/thumb; do \
      find "$d" -mindepth 1 -maxdepth 1 -type d ! -name 'v7e-m*' -exec rm -rf {} +; \
    done; \
    rm -rf arm-none-eabi/lib/arm lib/gcc/arm-none-eabi/*/arm share/doc share/info share/man share/gdb \
           bin/arm-none-eabi-lto-dump libexec/gcc/arm-none-eabi/*/f951 \
           arm-none-eabi/include/c++/*/experimental lib/python* include/gdb

# xPack RISC-V GCC for the coprocessor. This is the version the MSDK bundles, so its
# makefiles' flags match. Dual-core projects (RISCV_LOAD=1) need it; Arm-only ones don't.
RUN set -eux; \
    U=https://github.com/xpack-dev-tools/riscv-none-elf-gcc-xpack/releases/download/v${RISCV_GCC_VERSION}; \
    F=xpack-riscv-none-elf-gcc-${RISCV_GCC_VERSION}; \
    case "$TARGETARCH" in \
      amd64) get $U/$F-linux-x64.tar.gz   0bb5f0c6a36f5197888fcd176e3734ec5b74167b5a631883f72ae3cbd47a97c3 rv.tar.gz ;; \
      arm64) get $U/$F-linux-arm64.tar.gz 64c70bb0b817bb9d9a700015bbb66450a7f238649346dd680bc897c783c68fb5 rv.tar.gz ;; \
    esac; \
    mkdir -p /opt/msdk-tools/riscv-gcc; \
    tar -xzf rv.tar.gz --strip-components=1 -C /opt/msdk-tools/riscv-gcc; \
    rm rv.tar.gz; \
    cd /opt/msdk-tools/riscv-gcc; \
    # The MSDK compiles the coprocessor with -march=rv32imc_zicsr_zifencei -mabi=ilp32, for which
    # GCC picks the default multilib (riscv-none-elf-gcc ... -print-multi-directory prints "."):
    # the top-level libraries, ELF32 RVC soft-float. The ~30 rv32*/ variants beside them are
    # never linked: 740 of this toolchain's 931 MB.
    find riscv-none-elf/lib lib/gcc/riscv-none-elf/*/ -mindepth 1 -maxdepth 1 -type d -name 'rv*' -exec rm -rf {} +; \
    rm -rf share/doc share/info share/man share/gdb lib/python* include/gdb \
           bin/riscv-none-elf-lto-dump libexec/gcc/riscv-none-elf/*/f951

# The MSDK's architecture-independent halves, from the release tarballs
RUN set -eux; \
    U=https://github.com/analogdevicesinc/msdk/releases/download/v${MSDK_VERSION}; \
    mkdir -p /opt/msdk; \
    get $U/Libraries.tar.xz ba7f33751dea4a1bd9081211eb9cfd35535b95834ef3d610487dfe545dbd29e0 libs.tar.xz; \
    get $U/Examples.tar.xz  25dba19ca172ef98568f4c321ccfa69b8c8547c56fd349b91496e13a4d331edf ex.tar.xz; \
    get $U/Tools.tar.xz     7c58b6924864599d09df74b18a3d510cffb8dce44ad1509694844c7a6554d7db tools.tar.xz; \
    tar -xJf libs.tar.xz -C /opt/msdk; \
    tar -xJf ex.tar.xz   -C /opt/msdk; \
    # of the 5.5 GB Tools tree, only this: max78002.mk includes it unconditionally
    # (`include $(CMSIS_ROOT)/../../Tools/Flash/flash.mk`), so a build cannot start without it.
    tar -xJf tools.tar.xz -C /opt/msdk ./Tools/Flash/flash.mk; \
    rm libs.tar.xz ex.tar.xz tools.tar.xz; \
    cd /opt/msdk; \
    # doxygen HTML (233 MB) and the prebuilt per-part archives (47 MB): we build from source
    rm -rf Libraries/PeriphDrivers/Documentation Libraries/PeriphDrivers/bin; \
    # stacks no MAX78002 task needs: no radio on this part, and no display/filesystem task yet
    rm -rf Libraries/Cordio Libraries/LVGL Libraries/FreeRTOS-Plus Libraries/SDHC Libraries/MAXUSB; \
    # one part's device support, not fourteen
    # keep GCC/ beside it: it is the shared gcc.mk / gcc_riscv.mk the part's own .mk includes
    find Libraries/CMSIS/Device/Maxim -mindepth 1 -maxdepth 1 -type d \
         ! -name MAX78002 ! -name GCC -exec rm -rf {} +; \
    find Libraries/Boards -mindepth 1 -maxdepth 1 -type d ! -name MAX78002 -exec rm -rf {} +; \
    find Libraries/PeriphDrivers/Include -mindepth 1 -maxdepth 1 -type d ! -name MAX78002 -exec rm -rf {} +; \
    # one part's examples, less the CNN ones (217 MB of weight blobs; no CNN task yet)
    find Examples -mindepth 1 -maxdepth 1 -type d ! -name MAX78002 -exec rm -rf {} +; \
    rm -rf Examples/MAX78002/CNN; \
    find . -name '*.pdf' -delete

# ---------------------------------------------------------------------------
FROM ubuntu:24.04

ARG MSDK_VERSION

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    MAXIM_PATH=/opt/msdk \
    ARM_GCC_ROOT=/opt/msdk-tools/arm-gcc \
    XPACK_GCC_ROOT=/opt/msdk-tools/riscv-gcc \
    MSDK_VERSION=${MSDK_VERSION} \
    PATH=/opt/msdk-tools/arm-gcc/bin:/opt/msdk-tools/riscv-gcc/bin:$PATH

# make drives the MSDK build; python3-venv for a venv of your own,
# poppler-utils for datasheet PDFs
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates git make python3 python3-venv poppler-utils \
        less vim-tiny file xxd \
    && rm -rf /var/lib/apt/lists/*

COPY --from=fetch /opt/msdk /opt/msdk
COPY --from=fetch /opt/msdk-tools /opt/msdk-tools
COPY scripts/templates/ /opt/msdk-templates/
COPY --chmod=755 scripts/max78002-build /usr/local/bin/max78002-build
COPY scripts/firmware_scan.py /usr/local/lib/firmware-scan/firmware_scan.py
COPY --chmod=755 scripts/firmware-scan /usr/local/bin/firmware-scan
COPY --chmod=755 scripts/smoke-test.sh /usr/local/bin/max78002-smoke-test

LABEL org.opencontainers.image.title="msdk-max78002" \
      org.opencontainers.image.description="Analog Devices MSDK ${MSDK_VERSION} for the MAX78002 EV Kit (Cortex-M4F + RISC-V) + Arm GNU Toolchain 14.3.Rel1 + xPack RISC-V GCC 12.2.0-3, with max78002-build"

WORKDIR /workdir
CMD ["/bin/bash"]
