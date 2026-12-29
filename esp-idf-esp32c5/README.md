# esp-idf-esp32c5 Docker image

**ESP-IDF v5.5.6** for the **ESP32-C5**, for building firmware for the **Espressif ESP32-C5-DevKitC-1**
(ESP32-C5-WROOM-1: 8 MB flash, 8 MB PSRAM, an RGB LED) headless: the agent box and the grader box of a
task for that board. About **1.8 GB unpacked**.

## Included

| Part | Version | Size | From |
|------|---------|------|------|
| ESP-IDF, with its submodules and examples (no docs, no git history) | v5.5.6 (`880a203a`) | 452 MB | git tag, checked against its commit |
| `riscv32-esp-elf` GCC, with rv32imac libraries only (the C5 and its LP core) | esp-14.2.0_20260121 | ~0.8 GB | `idf_tools.py`, sha256 from the release's `tools/tools.json` |
| `esp-rom-elfs` (ROM symbols for panic backtraces) | 20260528 | | `idf_tools.py` |
| IDF's Python env (`idf.py`, `esptool.py`, kconfgen, ...) | | 94 MB | `idf_tools.py install-python-env` |
| Ubuntu 24.04 + cmake, ninja, python3, python3-venv, git, make | 24.04 | | apt |
| `led_strip` (WS2812 driver), as an IDF component | 3.1.1 | under 1 MB | ESP component registry, sha256-pinned zip |
| `esp32c5-build`, `esp32c5-smoke-test`, templates `hello` and `led` | | | this folder's `scripts/` |

The Wi-Fi, PHY, coexistence and Bluetooth controller blobs of the other chips are removed; the
ESP32-C5's stay (Wi-Fi, NimBLE and 802.15.4 build). Builds work with the network off, and as any user.

## Not included

- OpenOCD and GDB: the board is flashed by the bench that holds it, with esptool over
  its USB Serial/JTAG.
- Components from the ESP component registry: DOP boxes run with the internet off, so a project's
  `idf_component.yml` dependencies (lvgl, esp_jpeg, ...) can't be fetched. That includes most of IDF's
  own LCD examples; `esp_lcd` itself, with its ST7789 driver, is here.

## Building a project

```bash
esp32c5-build [-o OUT_DIR] PROJECT [idf.py options ...]
```

`PROJECT` is an ESP-IDF project folder. It is copied to a fresh folder and built there with
`idf.py set-target esp32c5 build`, so the project folder is never written to (a `build/` or `sdkconfig`
in it is ignored: settings go in `sdkconfig.defaults`). `OUT_DIR` (default `./build/esp32c5`) gets:

| File | What |
|------|------|
| `<name>.bin` | the whole flash image: bootloader, partition table and app, merged from `0x0`. Flash this one at `0x0` |
| `<name>.app.bin` | the app alone |
| `<name>.elf`, `<name>.map` | the app's ELF and link map |
| `flash_args` | what `idf.py flash` would write, for `esptool.py write_flash @flash_args` |

It runs IDF's own Python first on `PATH`, so it works with another venv active (a grader's pytest venv).

The ESP32-C5's bootloader sits at `0x2000`, so `<name>.bin` starts with 8 KB of `0xFF`. It is still flashed
at `0x0`.

## The board

Checked on a real ESP32-C5-DevKitC-1 (the bench's: ESP32-C5HR8 rev 1.2, MAC `10:bd:a3:dd:a5:98`):

- **Console:** USB Serial/JTAG on the USB-C port marked USB (`303a:1001`, serial = MAC). UART0 is on the
  other port, through a USB-UART bridge.
- **RGB LED:** one WS2812 on GPIO27, driven with `led_strip` (`REQUIRES led_strip`).

Templates in `/opt/esp/templates`:
- `hello`: prints on the console once a second;
- `led`: cycles the RGB LED through red, green, blue and off, and prints each.

## Smoke test

```bash
docker run --rm --network none esp-idf-esp32c5 esp32c5-smoke-test
```

Builds the two templates, IDF's `hello_world`, Wi-Fi station and NimBLE peripheral, an LP-core example and an
802.15.4 project, then `hello` again with a Python venv first on `PATH`.
