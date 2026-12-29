# nrf-connect-sdk Docker image

Nordic's **nRF Connect SDK v3.4.3** (Zephyr 4.4.2) for the **nRF52840 DK** (PCA10056, Cortex-M4F) and
the **nRF9151 DK** (PCA10171, Cortex-M33 with TrustZone and an LTE modem), with the Zephyr SDK 1.0.1
Arm GCC, for building their firmware headless: the agent box and the grader box of a task for either
kit. About **3.4 GB unpacked**.

## Included

| | |
|---|---|
| nRF Connect SDK `v3.4.3` | `sdk-nrf`, `sdk-zephyr` and the modules these two chips use, in `/opt/ncs`: Bluetooth LE (SoftDevice Controller), TF-M, MCUboot, the LTE modem library, crypto, LittleFS, FatFs, zcbor, nanopb, cJSON |
| Zephyr SDK 1.0.1 | `arm-zephyr-eabi` GCC only, with the Cortex-M4F and Cortex-M33 multilibs, in `/opt/zephyr-sdk-1.0.1` |
| `ncs-build` | builds an application for either kit, then runs `ncs-check-image` |
| `ncs-check-image` | the bench's own checks on the image to flash (`firmware_scan.py`, a copy from `dop-boards`) |
| templates | `/opt/ncs-templates/hello`, for both kits |

The Zephyr SDK is checked against its sha256, the SDK is fetched at its release tag, and the Python
packages are the versions Nordic pins for the release. Nothing needs the internet at run time.

## Not included

- **SEGGER J-Link and nrfutil.** J-Link's license forbids redistribution. The bench flashes the kits.
- **Matter, Thread, Wi-Fi, Zigbee**, and the modules of other vendors' chips.
- **Docs and tests** of the SDK, and its git history.

## Building an application

```sh
ncs-build -b nrf52840dk|nrf9151dk [-o OUT_DIR] [-n NAME] PROJECT [-- CMake args...]
```

`PROJECT` is a normal application folder (`CMakeLists.txt`, `prj.conf`, `src/`). It is built in a fresh
copy, so nothing is written to it. Outputs `NAME.hex` (everything to flash, merged: TF-M and a bootloader
too, if there are any) and `NAME.elf` in `OUT_DIR`. `-b` also takes a full target, and defaults to
`$NCS_BOARD`.

| `-b` | Target | |
|---|---|---|
| `nrf52840dk` | `nrf52840dk/nrf52840` | |
| `nrf9151dk` | `nrf9151dk/nrf9151/ns` | the application is non-secure, beside TF-M; the modem library needs this |
| `nrf9151dk/nrf9151` | the same | secure only, no TF-M: smaller, no modem |

**A non-secure nRF9151 application must choose its flash layout.** The board's default keeps the first
64 KB for MCUboot, even when no bootloader is built. The result builds without a warning, starts at
`0x10000`, and leaves a dead board (hard fault from blank flash, measured on the kit). The `hello`
template carries Nordic's no-bootloader layout and TF-M's minimal profile, the only one that fits it:
`boards/nrf9151dk_nrf9151_ns.overlay` and `.conf`. The other way is a `sysbuild.conf` with
`SB_CONFIG_BOOTLOADER_MCUBOOT=y`. `ncs-build` refuses an image with nothing at address 0.

## What the bench would refuse

`ncs-build` keeps nothing if the image

- **writes the UICR**, which holds the chip's debug lock, or anything outside the 1 MB of flash;
- **can write the nRF9151's `UICR.ERASEPROTECT`**, which blocks the chip erase that recovers a kit whose
  debug port is locked. The compiler loads the UICR's base and stores at `+0x30`, so the register's own
  address never appears in the image; the check follows the base to the store. Reading the UICR is fine.

## Smoke test

`ncs-smoke-test` builds `hello` for both kits (with and without TF-M, and with a Python venv first on
`PATH`, as in a grader), a Bluetooth LE sample and the modem's `at_client`. Then it builds what must be
refused (no bootloader and the default layout; `ERASEPROTECT` written both ways; UICR and out-of-flash
images), and fails if any gets through or fails for another reason.

## The kits

| | nRF52840 DK | nRF9151 DK |
|---|---|---|
| Core | Cortex-M4F, 64 MHz | Cortex-M33, 64 MHz |
| Memory | 1 MB flash, 256 KB RAM | 1 MB flash, 256 KB RAM |
| Console | UART0 through the on-board J-Link, 115200 8N1 | the same (TF-M logs on the second port) |
| LEDs, buttons | `led0`..`led3`, `sw0`..`sw3` | the same |

## Build

```sh
docker build -t nrf-connect-sdk .
docker run --rm nrf-connect-sdk ncs-smoke-test
```
