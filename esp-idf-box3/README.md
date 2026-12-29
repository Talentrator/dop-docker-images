# esp-idf-box3 Docker image

**ESP-IDF v5.5.6** for the **Espressif ESP32-S3-BOX-3** (ESP32-S3, 16 MB flash, 16 MB octal PSRAM, 2.4" 320x240
ILI9341 LCD, GT911 touch, ES8311 speaker codec, two microphones on an ES7210, 6-axis IMU), for building its
firmware headless: the agent box and the grader box of a task for that board. About **2.1 GB unpacked** (the
`esp-idf-esp32s3` image plus about 1 MB).

## Included

| Part | Version | From |
|------|---------|------|
| Everything in [`esp-idf-esp32s3`](../esp-idf-esp32s3): ESP-IDF, the `xtensa-esp32s3-elf` GCC, IDF's Python env, `esp32s3-build` | v5.5.6 | `FROM` that image, pinned by digest |
| `esp_codec_dev` (ES8311, ES7210 and other codecs) | 1.6.2 | ESP component registry, sha256-pinned zip |
| `esp_lcd_ili9341` | 2.1.0 | the same |
| `esp_lcd_touch`, `esp_lcd_touch_gt911` | 1.2.1, 1.2.2 | the same |
| `box3-build`, `box3-smoke-test`, the board's `sdkconfig.board`, templates `hello`, `probe`, `lcd`, `audio` | | this folder's `scripts/` |

Builds work with the network off, and as any user. The drivers live with IDF's own components, so a project
gets them with `REQUIRES esp_lcd_ili9341` and so on, from `box3-build` or plain `idf.py`, without the
component manager. LVGL and Espressif's `esp-box-3` BSP are not in it.

## Building a project

```bash
box3-build [-o OUT_DIR] PROJECT [idf.py options ...]
```

`esp32s3-build` with the board's defaults (`/opt/esp/box3/sdkconfig.board`: 16 MB flash, console on the
USB-C port's USB Serial/JTAG) placed before the project's own `sdkconfig.defaults`, which wins where they
differ. The project folder is never written to. `OUT_DIR` (default `./build/box3`) gets `<name>.bin`
(bootloader + partition table + app, merged; flash it at `0x0`), `<name>.app.bin`, `<name>.elf`,
`<name>.map` and `flash_args`.

## The board

Checked on a real ESP32-S3-BOX-3 (the bench's, MAC `80:45:6b:63:a9:c0`):

- **LCD:** ILI9341, SPI MOSI GPIO6, SCK GPIO7, CS GPIO5, DC GPIO4; reset GPIO48, active **high** and shared
  with the touch controller; backlight GPIO47, high = on.
- **I2C:** SDA GPIO8, SCL GPIO18: GT911 at `0x14` (it can also come up at `0x5D`), ES8311 `0x18`, ES7210
  `0x40`, IMU `0x68` (`WHO_AM_I` `0x60` on this board).
- **I2S:** MCLK GPIO2, BCLK GPIO17, LRCK GPIO45, DOUT GPIO15 (speaker), DIN GPIO16 (microphones); the
  speaker amplifier's enable is GPIO46.
- **PSRAM:** 16 MB octal (`CONFIG_SPIRAM=y`, `CONFIG_SPIRAM_MODE_OCT=y`); off by default.
- **Console:** USB Serial/JTAG on the USB-C port (`303a:1001`, serial = MAC). There is no user LED.

Templates in `/opt/esp/box3/templates`:
- `hello`: prints on the console once a second;
- `probe`: lists the I2C devices and prints the IMU's and touch controller's IDs and the PSRAM size;
- `lcd`: brings up the LCD and draws colors;
- `audio`: plays 1 kHz on the speaker while recording the microphones, and prints both levels. On the bench
  board: `mic rms: silence 85, 1 kHz tone 736` and `audio loopback OK`, so audio tasks can be graded from
  the console.

## Smoke test

```bash
docker run --rm --network none esp-idf-box3 box3-smoke-test
```

Builds the four templates, a project with no `sdkconfig.defaults` (and checks it got 16 MB flash), IDF's
`hello_world` and Wi-Fi station, then `audio` again with a Python venv first on `PATH`.
