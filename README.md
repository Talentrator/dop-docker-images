# dop-docker-images

Docker images for DOP environments (agent boxes and grader boxes), one folder each.
Every folder is built and smoke-tested for `linux/amd64` and `linux/arm64` by GitHub Actions and
published to GHCR as `ghcr.io/talentrator/dop-docker-images/<folder>`.

| Image | What it is | Unpacked |
|-------|------------|----------|
| [`zephyr`](zephyr) | Zephyr v4.4.2 + SDK 1.0.1 for QEMU, Nordic nRF, STM32 and ESP32, with the flashing tools | ~10 GB |
| [`zephyr-qemu`](zephyr-qemu) | Zephyr v4.4.2 + SDK 1.0.1 for QEMU boards only; fits a 10 GB Daytona sandbox | ~5.2 GB |
| [`zephyr-qemu-arm`](zephyr-qemu-arm) | Zephyr v4.4.2 + SDK 1.0.1 for the Arm QEMU boards only (`qemu_cortex_m3`, `_r5`, `_a9`) | ~2.3 GB |
| [`zephyr-renode`](zephyr-renode) | Zephyr v4.4.2 + SDK 1.0.1 + Renode 1.17.0 for STM32F0/F4/F7, nRF52840 and Cortex-R8 boards | ~2.6 GB |
| [`simplicity-sdk`](simplicity-sdk) | Silicon Labs Simplicity SDK 2026.6.2 + slc-cli + GCC 14.2.Rel1 for EFR32 Series 2 (xG24 Dev Kit) | ~4.1 GB |
| [`stm32cube-h5`](stm32cube-h5) | STM32CubeH5 1.7.0 + Arm GNU Toolchain 14.3.Rel1 + CMake for the NUCLEO-H503RB (STM32H503), with `stm32h5-build` | ~1 GB |
| [`arduino-unoq`](arduino-unoq) | arduino-cli 1.6.0 + arduino:zephyr 0.55.0 + ArduinoGraphics 1.1.5 for the Arduino UNO Q (STM32U585), with `unoq-build` | ~1.4 GB |
| [`esp-idf-esp32s3`](esp-idf-esp32s3) | ESP-IDF v5.5.6 + xtensa-esp-elf GCC 14.2 for the ESP32-S3 (Adafruit Feather ESP32-S3 Reverse TFT), with `esp32s3-build` | ~2.0 GB |
| [`esp-idf-atoms3r`](esp-idf-atoms3r) | `esp-idf-esp32s3` + esp_codec_dev 1.6.2 for the M5Stack AtomS3R on an Atomic Echo Base (ESP32-S3, GC9107 LCD, ES8311 audio), with `atoms3r-build` | ~2.6 GB |
| [`esp-idf-box3`](esp-idf-box3) | `esp-idf-esp32s3` + LCD, touch and audio drivers for the Espressif ESP32-S3-BOX-3, with `box3-build` | ~2.1 GB |
| [`esp-idf-esp32c5`](esp-idf-esp32c5) | ESP-IDF v5.5.6 + riscv32-esp-elf GCC 14.2 for the ESP32-C5 (Espressif ESP32-C5-DevKitC-1), with `led_strip` and `esp32c5-build` | ~1.8 GB |
| [`mtb-psoc6`](mtb-psoc6) | Infineon ModusToolbox libraries (PDL 3.19.0, HAL 2.7.4, BSP 5.0.1, FreeRTOS) + Arm GNU Toolchain 14.3.Rel1 for the CY8CKIT-062S2-AI (PSoC 62S2), with `psoc6-build` | ~0.9 GB |
| [`pico-sdk`](pico-sdk) | Raspberry Pi pico-sdk 2.3.1 + picotool 2.3.1 + Arm GNU Toolchain 14.3.Rel1 for the Raspberry Pi Pico 2 (RP2350) and the RP2040 Picos, with `pico-build` | ~1.1 GB |
| [`arduino-nano-matter`](arduino-nano-matter) | arduino-cli 1.6.0 + SiliconLabs:silabs 5.0.0 + GCC 12.2.rel1 for the Arduino Nano Matter (MGM240S, EFR32MG24), with `nano-matter-build` | ~1.5 GB |
| [`stm32cube-wb0`](stm32cube-wb0) | STM32CubeWB0 1.5.0 (HAL, BSP, STM32_BLE stack, FreeRTOS) + Arm GNU Toolchain 14.3.Rel1 + CMake for the NUCLEO-WB09KE (STM32WB09), with `stm32wb0-build` | ~0.9 GB |
| [`stm32cube-u3`](stm32cube-u3) | STM32CubeU3 1.5.0 (HAL, BSP, ThreadX, USBX) + a driver for the X-NUCLEO-GFX01M2 display + Arm GNU Toolchain 14.3.Rel1 + CMake for the NUCLEO-U385RG-Q (STM32U385), with `stm32u3-build` | ~1.1 GB |
| [`msdk-max78002`](msdk-max78002) | Analog Devices MSDK 2024_10 + Arm GNU Toolchain 14.3.Rel1 + xPack RISC-V GCC 12.2.0-3 for the MAX78002 EV Kit (Cortex-M4F + RISC-V coprocessor), single- or dual-core, with `max78002-build` | ~1.2 GB |
| [`nrf-connect-sdk`](nrf-connect-sdk) | Nordic nRF Connect SDK v3.4.3 (Zephyr 4.4.2) + Zephyr SDK 1.0.1 Arm GCC for the nRF52840 DK and the nRF9151 DK, with `ncs-build` | ~2.5 GB |
| [`openems`](openems) | openEMS 0.37.0 FDTD electromagnetic solver + CSXCAD with their Python modules (python3 3.13, numpy, h5py), built from source, for PCB antenna and RF tasks, with `openems-smoke-test` | ~1.2 GB |

For DOP, always use the pinned digest a workflow run prints in its summary, not a tag:
`ghcr.io/talentrator/dop-docker-images/<image>@sha256:<digest>`.

## Adding an image

1. Put its `Dockerfile` (and anything it copies) in a new folder, with a smoke test installed in the
   image as a command that exits non-zero on a failure.
2. Copy `.github/workflows/zephyr-qemu.yml` to `.github/workflows/<folder>.yml` and change the folder name,
   the version ARG, the smoke-test command and the description. The build, test and publish steps are shared in
   `.github/workflows/image.yml`.

This repo was `Talentrator/zephyr_env_dop`; images published before the rename stay at
`ghcr.io/talentrator/zephyr_env_dop`.
