# stm32cube-u3 Docker image

ST **STM32CubeU3 1.5.0** with the **Arm GNU Toolchain 14.3.Rel1**, CMake and Ninja, for building
STM32U385 firmware headless: the agent box and the grader box of a task for the **NUCLEO-U385RG-Q**
(STM32U385RGT6Q: Cortex-M33 at up to 96 MHz, 1 MB flash, 256 kB RAM). About **1.1 GB unpacked**.

## Included

| Part | Version | Size | From |
|------|---------|------|------|
| STM32CubeU3, trimmed (below) | 1.5.0 | 144 MB | GitHub `STMicroelectronics/STM32CubeU3` tag, submodules at the commits it pins |
| Arm GNU Toolchain (`arm-none-eabi`), Armv8-M Mainline libraries only, no GDB | 14.3.Rel1 | 282 MB | developer.arm.com |
| Ubuntu 24.04 + CMake, Ninja, make, git, python3, python3-venv, poppler-utils | 24.04 | the rest | apt |
| `stm32u3-build`, `stm32u3-smoke-test`, `$STM32U3_CMAKE/stm32u3.cmake`, `/opt/st/templates/hello` | | | this folder's `scripts/` |

Of STM32CubeU3, at `$STM32CUBEU3` (`/opt/st/STM32CubeU3`):

| Part | Where |
|------|-------|
| CMSIS Core, RTOS2 headers, STM32U3 device headers, startup files, GCC linker scripts | `Drivers/CMSIS` |
| HAL and LL drivers | `Drivers/STM32U3xx_HAL_Driver` |
| NUCLEO BSP (`BSP_LED_*`, `BSP_PB_*`, `BSP_COM_*`) | `Drivers/BSP/STM32U3xx_Nucleo` |
| ThreadX (Cortex-M33 port), its CMSIS-RTOS2 wrapper, USBX (device side) | `Middlewares/ST` |
| The NUCLEO-U385RG-Q's examples, LL examples, mixed examples, template, ThreadX and USBX device applications, in their STM32CubeIDE layout | `Projects/NUCLEO-U385RG-Q` |

Every download is checked against its sha256.

## Not included

| Left out | Why |
|----------|-----|
| Other boards' projects and BSPs, IAR (`EWARM`) and Keil (`MDK-ARM`) project files | the NUCLEO-U385RG-Q only, with GCC |
| Root-of-trust, OpenBootloader, FileX and mbedTLS projects, mcuboot | they need ST's provisioning tools, a key-provisioned chip, an SD card or 100s of MB of extra middleware |
| TrustZone projects | they need option bytes the bench never changes |
| USB host projects, USBX's host side and its network classes (CDC-ECM, RNDIS) | nothing is plugged into the board's USB port; NetX Duo isn't here |
| NetX Duo, FileX, LevelX, CMSIS DSP/NN | not used by the projects above |
| GCC libraries for every core but Armv8-M Mainline, GDB | the STM32U3 is a Cortex-M33, and there is no probe in the box |
| STM32CubeMX, STM32CubeProgrammer, STM32CubeCLT | ST serves them behind a login. Nothing in a build needs them; the bench flashes the kit with probe-rs |

## Building a project

```bash
stm32u3-build [-o OUT_DIR] [-t BUILD_TYPE] PROJECT [cmake -D options ...]
```

`PROJECT` is a folder. It is copied to a fresh folder and built there with CMake and Ninja; the sources
are never written to. `NAME.elf`, `.hex`, `.bin` and `.map` land in `OUT_DIR` (default `./build`).
`BUILD_TYPE` is `Release` (`-Os -g`, the default) or `Debug` (`-Og -g3`).

**With a `CMakeLists.txt`**, it is built as it is. `stm32u3_firmware()` does the board's part:

```cmake
cmake_minimum_required(VERSION 3.22)
project(hello C ASM)
include($ENV{STM32U3_CMAKE}/stm32u3.cmake)
stm32u3_firmware(hello
  SOURCES Src/main.c
  INCLUDES Inc)          # options: DEFINES, LINKER_SCRIPT, BSP, GFX01M2, THREADX, CMSIS_RTOS2, USBX, LL, NO_HAL
```

It adds the CMSIS startup file and `system_stm32u3xx.c`, ST's newlib stubs (`_write()` sends each
byte to `__io_putchar()`, which the project must define to reach a UART), all HAL/LL sources (a
module builds only when its `HAL_*_MODULE_ENABLED` is set in `stm32u3xx_hal_conf.h`), a default
`stm32u3xx_hal_conf.h` (every module on) when the project has none, and CMSIS's
`STM32U385xx_FLASH.ld`. A project's own startup, system file, syscalls or linker script win. See
[`scripts/cmake/stm32u3.cmake`](scripts/cmake/stm32u3.cmake).

**Without one**, the folder is taken as an ST example (`Src/`, `Inc/`, `STM32CubeIDE/*.ld`, `syscalls.c`)
and built as it is, with ThreadX, CMSIS-RTOS2, USBX, the BSP and LL turned on when its sources include them:

```bash
cp -r $STM32CUBEU3/Projects/NUCLEO-U385RG-Q/Examples/GPIO/GPIO_IOToggle /workdir/app
stm32u3-build /workdir/app                     # -> /workdir/build/GPIO_IOToggle.hex
```

`/opt/st/templates/hello` is a minimal project: `printf` over the ST-LINK virtual COM port and a
blinking LED.

## Firmware the bench refuses

There is no spare board on the bench, so it never flashes an image that could lock the chip for good. `stm32u3-build` runs the same check on what it builds (`firmware-scan stm32 FILE...`, a copy of `firmware_scan.py` from the dop-boards repo) and fails, keeping no image, when it finds the option-byte keys (`FLASH_OPTKEY1` / `FLASH_OPTKEY2`, `HAL_FLASH_OB_Unlock`): read-out protection, write protection and TrustZone. The message says what was found, so a build that would be refused at grading fails here instead.

## The NUCLEO-U385RG-Q with the X-NUCLEO-GFX01M2

| | |
|---|---|
| Console | USART1, TX PA9 / RX PA10, AF7, through the ST-LINK V3EC's virtual COM port, 115200 8N1 |
| User LED | LD2, green, PA5, active high. PA5 is also the LCD's SPI clock: one or the other |
| User button | B1, PC13, active high (pressed = 1) |
| Clock | 12 MHz from the MSI at reset (`SystemCoreClock`); ST's examples run 96 MHz, see `clock_init()` in the gfx template |
| LCD | 2.2", 240x320, ILI9341V: SPI1 SCK PA5, MISO PA6, MOSI PA7, CS PC7, D/C PB10, RESET PA1, TE PA0 |
| NOR flash | 8 MB MX25L6433F: SPI2 SCK PB13, MISO PB14, MOSI PB15, CS PA8. The bench does not erase it |
| Joystick | active low: LEFT PC9, RIGHT PB0, UP PC0, DOWN PB4, CENTER PC6 |
| Flashing | not in the image. The bench flashes `.hex`, `.elf` or `.bin` with probe-rs |

A mass or bank erase from firmware needs core-voltage range 1 (`HAL_PWREx_ControlVoltageScaling`): in
range 2, where the chip is after reset, it ends in `PGSERR`.

The shield's pins were checked on the real board. `/opt/st/gfx01m2` is a small driver for it
(`gfx01m2.h`: LCD drawing and pixel read-back, NOR flash, joystick); add it with the `GFX01M2`
option. `/opt/st/templates/gfx` tries all of it. ST's own BSP for the shield is only in X-CUBE-DISPLAY,
behind a login.

## Smoke test

```bash
docker run --rm ghcr.io/talentrator/dop-docker-images/stm32cube-u3:latest stm32u3-smoke-test
```

It builds the hello and gfx templates, ST's `UART_Printf`, `GPIO_IOToggle`, LL
`USART_Communication_Tx_VCP_Init`, the ThreadX `Tx_Thread_Creation` and USBX `Ux_Device_CDC_ACM`
applications, then hello again with a Python venv first on PATH, and exits non-zero on any failure.

## Build

```bash
docker build -t stm32cube-u3 .
```

CI builds it natively for `linux/amd64` and `linux/arm64` and publishes
`ghcr.io/talentrator/dop-docker-images/stm32cube-u3:{latest,1.5.0,sha-<short>}`. In DOP, use the
multi-arch index digest from the run summary.
