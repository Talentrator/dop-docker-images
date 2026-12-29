# syntax=docker/dockerfile:1.7
#
# ESP-IDF image for the ESP32-C5: the agent box and the grader box of a task for the
# Espressif ESP32-C5-DevKitC-1 (ESP32-C5-WROOM-1: 8 MB flash, 8 MB PSRAM, RGB LED).
#   SDK     : ESP-IDF v5.5.6 (git tag, checked against its commit), with its
#             submodules and examples; the Wi-Fi, PHY, coexistence and
#             Bluetooth blobs of the other chips are removed
#   Tools   : the riscv32-esp-elf GCC and esp-rom-elfs (from idf_tools.py, which
#             checks each archive against the sha256 in the release's
#             tools/tools.json), with the C5's libraries only; IDF's Python env,
#             CMake and Ninja. The same GCC builds for the C5's LP core.
#   Added   : led_strip 3.1.1 (Espressif's driver for the kit's RGB LED) as an IDF
#             component, from the ESP component registry, pinned by sha256
#   Helper  : esp32c5-build, which builds a project and writes one merged
#             image (bootloader at 0x2000 + partition table + app) to flash at 0x0
#   Arches  : linux/arm64 and linux/amd64
#
# Nothing is fetched at runtime: DOP boxes run with internet off. So no
# component manager dependencies either (no idf_component.yml with
# dependencies): projects use what is in ESP-IDF, and led_strip.
#
# Not in it: OpenOCD and GDB. The board is flashed with esptool by the bench that holds it.
#
# Build (native): docker build -t esp-idf-esp32c5 .

# Declared once, before any stage: the publish workflow reads the version tag from this line
ARG IDF_VERSION=5.5.6

FROM ubuntu:24.04 AS fetch

ARG IDF_VERSION
ARG IDF_COMMIT=880a203ae603d08a94d06aa01e0d6761958e5e9e

ENV LANG=C.UTF-8 LC_ALL=C.UTF-8 \
    IDF_PATH=/opt/esp/idf \
    IDF_TOOLS_PATH=/opt/esp/tools \
    IDF_PYTHON_ENV_PATH=/opt/esp/python

RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates curl git python3 python3-venv python3-pip \
    && rm -rf /var/lib/apt/lists/*

# ESP-IDF at its release tag, checked against the tag's commit, without its git history
RUN set -eux; \
    git clone -q --depth 1 --branch v${IDF_VERSION} --recurse-submodules --shallow-submodules -j8 \
        https://github.com/espressif/esp-idf.git $IDF_PATH; \
    cd $IDF_PATH; \
    test "$(git rev-parse HEAD)" = "$IDF_COMMIT"; \
    # IDF reads its version from version.txt when it isn't a git checkout
    echo "v${IDF_VERSION}" > version.txt; \
    find . -name .git -prune -exec rm -rf {} +; \
    rm -rf docs; \
    # blobs for the other chips (the C5's own stay)
    for d in components/esp_wifi/lib components/esp_phy/lib components/esp_coex/lib; do \
      [ -d $d ] && find $d -mindepth 1 -maxdepth 1 -type d ! -name esp32c5 -exec rm -rf {} +; \
    done; \
    find components/bt/controller/lib_esp32* -maxdepth 0 -type d 2>/dev/null | grep -v 'lib_esp32c5$' | xargs -r rm -rf; \
    du -sh $IDF_PATH

# the esp32c5 compiler and ROM ELFs only, and IDF's Python environment
RUN set -eux; \
    cd $IDF_PATH; \
    python3 tools/idf_tools.py --non-interactive install riscv32-esp-elf esp-rom-elfs; \
    mkdir -p $IDF_PYTHON_ENV_PATH; \
    python3 tools/idf_tools.py --non-interactive install-python-env; \
    rm -rf $IDF_TOOLS_PATH/dist /root/.cache; \
    # stable paths for the runtime ENV, whatever the tool versions
    ln -s $(dirname $(find $IDF_TOOLS_PATH/tools/riscv32-esp-elf -path '*/bin/riscv32-esp-elf-gcc' | head -1)) /opt/esp/toolchain-bin; \
    ln -s $(find $IDF_TOOLS_PATH/tools/esp-rom-elfs -mindepth 1 -maxdepth 1 -type d | head -1) /opt/esp/rom-elfs; \
    ls -l /opt/esp; du -sh $IDF_TOOLS_PATH $IDF_PYTHON_ENV_PATH; \
    # the C5 (and its LP core) link rv32imac's libraries: the other chips' go
    find $IDF_TOOLS_PATH/tools/riscv32-esp-elf -type d -name 'rv32*' -prune ! -name rv32imac_zicsr_zifencei -exec rm -rf {} +; \
    du -sh $IDF_TOOLS_PATH; \
    chmod -R a+rX /opt/esp

ARG LED_STRIP_VERSION=3.1.1
ARG LED_STRIP_SHA256=47dc5e648a48a2f0a0994063521344a4c0541ae18c86be9380c6af8d0bf9d0d5
RUN set -eux; \
    curl -fsSL -o /tmp/led.zip \
      https://components-file.espressif.com/components/espressif/led_strip/${LED_STRIP_VERSION}/espressif__led_strip-v${LED_STRIP_VERSION}.zip; \
    echo "${LED_STRIP_SHA256}  /tmp/led.zip" | sha256sum -c -; \
    python3 -m zipfile -e /tmp/led.zip $IDF_PATH/components/led_strip; \
    # an IDF component now, not a managed one: its manifest would send the component manager online
    rm -rf /tmp/led.zip $IDF_PATH/components/led_strip/test_apps $IDF_PATH/components/led_strip/idf_component.yml; \
    chmod -R a+rX $IDF_PATH/components/led_strip

# ---------------------------------------------------------------------------
FROM ubuntu:24.04

ARG IDF_VERSION

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    IDF_VERSION=${IDF_VERSION} \
    IDF_PATH=/opt/esp/idf \
    IDF_TOOLS_PATH=/opt/esp/tools \
    IDF_PYTHON_ENV_PATH=/opt/esp/python \
    IDF_TARGET=esp32c5 \
    ESP_ROM_ELF_DIR=/opt/esp/rom-elfs/ \
    IDF_COMPONENT_MANAGER=1 \
    IDF_CCACHE_ENABLE=0 \
    PATH=/opt/esp/idf/tools:/opt/esp/toolchain-bin:/opt/esp/python/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

# cmake and ninja for idf.py, python3 for IDF's env, python3-venv for a venv
# of your own (graders make one), git and make for whoever wants them
RUN apt-get update && apt-get install -y --no-install-recommends \
        ca-certificates cmake ninja-build git make python3 python3-venv libusb-1.0-0 \
        less vim-tiny file xxd \
    && rm -rf /var/lib/apt/lists/*

COPY --from=fetch /opt/esp /opt/esp

COPY --chmod=755 scripts/esp32c5-build /usr/local/bin/esp32c5-build
COPY --chmod=755 scripts/smoke-test.sh /usr/local/bin/esp32c5-smoke-test
COPY scripts/templates /opt/esp/templates

# idf.py works for any user: it writes only to the project's build folder
RUN set -eux; \
    idf.py --version; \
    riscv32-esp-elf-gcc --version | head -1; \
    esptool.py version | tail -1

LABEL org.opencontainers.image.title="esp-idf-esp32c5" \
      org.opencontainers.image.description="ESP-IDF v${IDF_VERSION} for the ESP32-C5 (Espressif ESP32-C5-DevKitC-1), with esp32c5-build"

WORKDIR /workdir
CMD ["/bin/bash"]
