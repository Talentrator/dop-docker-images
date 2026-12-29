# syntax=docker/dockerfile:1.7
#
# Nordic nRF Connect SDK for the nRF52840 DK (PCA10056) and the nRF9151 DK
# (PCA10171): the agent box and the grader box of a task for either kit.
#   SDK     : sdk-nrf with sdk-zephyr and only the modules these two chips use:
#             Bluetooth LE (SoftDevice Controller), TF-M, MCUboot, the LTE modem
#             library, crypto, file systems. Not Matter, Thread or Wi-Fi.
#   Tools   : the Zephyr SDK's arm-zephyr-eabi GCC (the version this nRF Connect
#             SDK release names), trimmed to Cortex-M4F and Cortex-M33; ncs-build
#   Arches  : linux/arm64 and linux/amd64
#
# Not in it: nrfutil, SEGGER J-Link (its license forbids redistribution) or any
# other flashing tool: the bench flashes the kit. Nothing here needs the
# internet at run time.
#
# Build (native): docker build -t nrf-connect-sdk .

# Declared once, before any stage: the publish workflow reads the version tag from this line
ARG NCS_VERSION=v3.4.3

FROM ubuntu:24.04

ARG TARGETARCH
ARG NCS_VERSION
ARG ZEPHYR_SDK_VERSION=1.0.1
ARG NCS_MODULES="zephyr cmsis cmsis_6 cmsis-dsp hal_nordic nrfxlib mcuboot mbedtls oberon-psa-crypto tf-psa-crypto trusted-firmware-m tf-m-tests psa-arch-tests qcbor t_cose picolibc segger littlefs fatfs zcbor nanopb cjson"

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    NCS_ROOT=/opt/ncs \
    NCS_VERSION=${NCS_VERSION} \
    ZEPHYR_BASE=/opt/ncs/zephyr \
    ZEPHYR_SDK_INSTALL_DIR=/opt/zephyr-sdk-${ZEPHYR_SDK_VERSION} \
    ZEPHYR_TOOLCHAIN_VARIANT=zephyr \
    NCS_VENV=/opt/ncs-venv \
    PATH=/opt/ncs-venv/bin:$PATH

RUN apt-get update && apt-get install -y --no-install-recommends \
        git cmake ninja-build gperf device-tree-compiler \
        curl ca-certificates xz-utils file make gcc libc6-dev \
        python3 python3-venv libmagic1 poppler-utils \
        less vim-tiny xxd \
    && rm -rf /var/lib/apt/lists/*

# The Zephyr SDK's minimal bundle and its Arm toolchain, each checked against its sha256
RUN set -eux; \
    case "$TARGETARCH" in \
      amd64) A=x86_64;  MIN=ca9bc0ff66fafca1dac9d592a36d953cf16d096a9d09b1c0357f021cf9f6a7eb; TC=21b85981cb5a1818d9bc53d82af80f208946ec038b982ff1907287572ed3a634 ;; \
      arm64) A=aarch64; MIN=d79c5bfc68e679488659bea289a4026e52a64f03338875c8c9c850fff13cee30; TC=b9805b691f2f0a8926c92694cae378d05ba07b76abca745e216fcc52753cc4d6 ;; \
      *) echo "Unsupported TARGETARCH: $TARGETARCH" >&2; exit 1 ;; \
    esac; \
    U=https://github.com/zephyrproject-rtos/sdk-ng/releases/download/v${ZEPHYR_SDK_VERSION}; \
    cd /tmp; \
    curl -fsSL --retry 5 -o min.tar.xz $U/zephyr-sdk-${ZEPHYR_SDK_VERSION}_linux-${A}_minimal.tar.xz; \
    curl -fsSL --retry 5 -o tc.tar.xz  $U/toolchain_gnu_linux-${A}_arm-zephyr-eabi.tar.xz; \
    printf '%s  min.tar.xz\n%s  tc.tar.xz\n' $MIN $TC | sha256sum -c -; \
    tar -xJf min.tar.xz -C /opt; \
    mkdir -p /opt/zephyr-sdk-${ZEPHYR_SDK_VERSION}/gnu; \
    tar -xJf tc.tar.xz -C /opt/zephyr-sdk-${ZEPHYR_SDK_VERSION}/gnu; \
    rm min.tar.xz tc.tar.xz; \
    cd /opt/zephyr-sdk-${ZEPHYR_SDK_VERSION}/gnu/arm-zephyr-eabi; \
    # of the multilibs, only Armv7E-M's (nRF52840, Cortex-M4F) and Armv8-M Mainline's (nRF9151, Cortex-M33)
    find . -depth -type d -path '*/thumb/*' -regex '.*/thumb/[^/]*' ! -name 'v7e-m*' ! -name 'v8-m.main*' -exec rm -rf {} +; \
    rm -rf share/doc share/info share/man share/gdb

# The SDK's source tree at its release tag. In one layer: what a build never reads goes
# (git history, docs, tests), and since west resolves this manifest's `import:` out of git,
# a frozen, flat copy of the manifest takes its place.
RUN set -eux; \
    python3 -m venv /opt/ncs-venv; \
    pip install --no-cache-dir west==1.4.0; \
    west init -m https://github.com/nrfconnect/sdk-nrf --mr ${NCS_VERSION} -o=--depth=1 /opt/ncs; \
    cd /opt/ncs; \
    F="-.*"; for m in ${NCS_MODULES}; do F="$F,+$m"; done; \
    west config manifest.project-filter -- "$F"; \
    west update --narrow --fetch-opt=--depth=1; \
    west manifest --freeze --active-only > /tmp/west-frozen.yml; \
    cp /tmp/west-frozen.yml nrf/west-frozen.yml; \
    west config manifest.file west-frozen.yml; \
    west config -d manifest.project-filter; \
    # nrf's and zephyr's .git stay without their objects: a build reads the commit id out of them
    # (rev-parse and .git/index; the boot banner prints it) but never the history
    find /opt/ncs -name .git -prune ! -path /opt/ncs/nrf/.git ! -path /opt/ncs/zephyr/.git -exec rm -rf {} +; \
    find /opt/ncs/nrf/.git/objects /opt/ncs/zephyr/.git/objects -type f -delete; \
    git config --system --add safe.directory '*'; \
    git -C nrf rev-parse --short=12 HEAD; git -C zephyr rev-parse --short=12 HEAD; \
    rm -rf /opt/ncs/zephyr/doc /opt/ncs/nrf/doc; \
    # of the tests, what every build of the SDK reads stays: Kconfig files, and nrf's unity and mocks
    find /opt/ncs/zephyr/tests /opt/ncs/nrf/tests -type f ! -name 'Kconfig*' \
         ! -path '/opt/ncs/nrf/tests/CMakeLists.txt' ! -path '/opt/ncs/nrf/tests/unity/*' ! -path '/opt/ncs/nrf/tests/mocks/*' -delete; \
    find /opt/ncs/zephyr/tests /opt/ncs/nrf/tests -type d -empty -delete; \
    west zephyr-export

# What the build scripts import, at the versions Nordic pins for this release. pip takes
# its list as constraints only without the extras (`pkg[extra]==1.0`) and index options.
RUN set -eux; cd /opt/ncs; \
    sed -E '/^ *--/d; s/\[[^]]*\]//' nrf/scripts/requirements-fixed.txt > /tmp/pins.txt; \
    pip install --no-cache-dir -c /tmp/pins.txt \
        -r zephyr/scripts/requirements-base.txt -r nrf/scripts/requirements-build.txt \
        -r bootloader/mcuboot/scripts/requirements.txt

COPY scripts/templates/ /opt/ncs-templates/
COPY scripts/firmware_scan.py /usr/local/lib/firmware-scan/firmware_scan.py
COPY --chmod=755 scripts/ncs-check-image /usr/local/bin/ncs-check-image
COPY --chmod=755 scripts/ncs-build /usr/local/bin/ncs-build
COPY --chmod=755 scripts/smoke-test.sh /usr/local/bin/ncs-smoke-test

LABEL org.opencontainers.image.title="nrf-connect-sdk" \
      org.opencontainers.image.description="Nordic nRF Connect SDK ${NCS_VERSION} + arm-zephyr-eabi GCC (Zephyr SDK ${ZEPHYR_SDK_VERSION}) for the nRF52840 DK and nRF9151 DK, with ncs-build"

WORKDIR /workdir
CMD ["/bin/bash"]
