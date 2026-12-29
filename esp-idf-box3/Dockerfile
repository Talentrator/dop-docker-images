# syntax=docker/dockerfile:1.7
#
# ESP-IDF image for the Espressif ESP32-S3-BOX-3: the agent box and the grader box of a task
# for that board.
#   Board   : ESP32-S3 with 16 MB flash and 16 MB octal PSRAM, 320x240 ILI9342C LCD, GT911 touch,
#             ES8311 speaker codec, ES7210 microphone ADC, 6-axis IMU
#   SDK     : ESP-IDF v5.5.6 and its esp32s3 toolchain, from the esp-idf-esp32s3 image
#             (this repo, pinned by digest)
#   Added   : Espressif's drivers for the board's parts, as IDF components, from the ESP component
#             registry, pinned by sha256: the boxes have no internet, so the component manager
#             can't fetch them. esp_codec_dev 1.6.2, esp_lcd_ili9341 2.1.0, esp_lcd_touch 1.2.1,
#             esp_lcd_touch_gt911 1.2.2
#   Helper  : box3-build, esp32s3-build with the board's sdkconfig defaults
#             (16 MB flash, console on USB Serial/JTAG) under the project's own
#   Arches  : linux/arm64 and linux/amd64 (the base image is multi-arch)
#
# Build (native): docker build -t esp-idf-box3 .

# Declared once, before any stage: the publish workflow reads the version tag from this line
ARG IDF_VERSION=5.5.6
ARG BASE=ghcr.io/talentrator/dop-docker-images/esp-idf-esp32s3@sha256:6b96698f5723296e66d9e15900544d848cab1cab7b4ec6abed78ca3db4f40baa

FROM ${BASE} AS fetch
RUN apt-get update && apt-get install -y --no-install-recommends curl unzip && rm -rf /var/lib/apt/lists/*
RUN set -eux; \
    get() { \
      curl -fsSL -o /tmp/c.zip \
        https://components-file.espressif.com/components/espressif/$1/$2/espressif__$1-v$2.zip; \
      echo "$3  /tmp/c.zip" | sha256sum -c -; \
      mkdir -p /out/$1; \
      unzip -q /tmp/c.zip -d /out/$1; \
      # an IDF component now, not a managed one: its manifest would send the component manager online
      rm -rf /out/$1/test_apps /out/$1/idf_component.yml; \
    }; \
    get esp_codec_dev       1.6.2 50b5d2b7687fd7f6e93fda110aecf00cfe12e2bd34d77b90a01efb6dd904d88d; \
    get esp_lcd_ili9341     2.1.0 73ecc783d35a3d43c7f0ecb3e1a996885cea6a64f0e58f5f264eb1244b13ef86; \
    get esp_lcd_touch       1.2.1 9b9e07eef64038956f4768d8eda8c00a25594295b1cd57adfb486c10c90e674a; \
    get esp_lcd_touch_gt911 1.2.2 91c4f99b51055b970e2efbcafcbf87b1ed470410731fd01dd753ba64d9ab17ed; \
    # the version macros cmake_utilities' cu_pkg_define_version() would define, without cmake_utilities
    sed -i 's/^include(package_manager)$//; s/^cu_pkg_define_version(.*/target_compile_definitions(${COMPONENT_LIB} PRIVATE ESP_LCD_ILI9341_VER_MAJOR=2 ESP_LCD_ILI9341_VER_MINOR=1 ESP_LCD_ILI9341_VER_PATCH=0)/' \
      /out/esp_lcd_ili9341/CMakeLists.txt; \
    grep -q VER_MAJOR=2 /out/esp_lcd_ili9341/CMakeLists.txt; \
    # what its manifest asked for
    sed -i 's/^set(REQ "esp_lcd")/set(REQ "esp_lcd" "esp_lcd_touch")/' /out/esp_lcd_touch_gt911/CMakeLists.txt; \
    grep -q '"esp_lcd_touch")' /out/esp_lcd_touch_gt911/CMakeLists.txt; \
    chmod -R a+rX /out

# ---------------------------------------------------------------------------
FROM ${BASE}

ARG IDF_VERSION

# in IDF's own components, so `REQUIRES esp_codec_dev` works in any project, with idf.py too
COPY --from=fetch /out/ /opt/esp/idf/components/

COPY --chmod=755 scripts/box3-build /usr/local/bin/box3-build
COPY --chmod=755 scripts/smoke-test.sh /usr/local/bin/box3-smoke-test
COPY scripts/sdkconfig.board /opt/esp/box3/sdkconfig.board
COPY scripts/templates /opt/esp/box3/templates

LABEL org.opencontainers.image.title="esp-idf-box3" \
      org.opencontainers.image.description="ESP-IDF v${IDF_VERSION} for the Espressif ESP32-S3-BOX-3, with its display, touch and audio drivers and box3-build"

WORKDIR /workdir
CMD ["/bin/bash"]
