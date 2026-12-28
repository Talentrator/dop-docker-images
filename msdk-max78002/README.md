# msdk-max78002 Docker image

Analog Devices' **MSDK** for the **MAX78002 EV Kit** (MAX78002EVKIT: Cortex-M4F at up to 120 MHz +
a RISC-V coprocessor + a CNN accelerator, 2.5 MB flash, 384 kB SRAM), with the **Arm GNU Toolchain
14.3.Rel1** and **xPack RISC-V GCC 12.2.0-3**, for building MAX78002 firmware headless: the agent
box and the grader box of a task for that kit. About **1.2 GB unpacked**.

It is not ADI's installer. That lays down 6.8 GB, of which `Tools/` is 5.5 GB of Eclipse and
x86_64-only binaries, so it could not build for arm64 at all. But the MSDK's `Libraries/` and
`Examples/` are architecture-independent, and its build system takes whatever compiler is on `PATH`
(`gcc.mk`: `PREFIX ?= arm-none-eabi`, with `TOOL_DIR` optional). So this image is the MSDK's sources
with toolchains that publish both arches.

## Included

| | |
|---|---|
| MSDK `v2024_10` | `Libraries/` (CMSIS device support, PeriphDrivers, MiscDrivers, EvKit_V1 board support) and `Examples/MAX78002/`, in `$MAXIM_PATH` = `/opt/msdk` |
| Arm GNU Toolchain 14.3.Rel1 | Armv7E-M multilibs only (the Cortex-M4F), in `/opt/msdk-tools/arm-gcc` |
| xPack RISC-V GCC 12.2.0-3 | the version the MSDK bundles; default multilib only, in `/opt/msdk-tools/riscv-gcc` |
| `max78002-build` | builds an MSDK project, single- or dual-core, then runs the bench's firmware check |
| `firmware-scan` | the bench's own check (`firmware_scan.py`, a copy from `dop-boards`) |
| templates | `/opt/msdk-templates/hello` and `/opt/msdk-templates/dualcore` |

Every download is checked against its sha256. Nothing needs the internet at run time.

## Not included

- **ADI's OpenOCD.** The bench flashes the kit; nothing here talks to hardware.
- **The CNN examples** (217 MB of weight blobs) and the CNN tools. No CNN task yet.
- **Cordio, LVGL, FreeRTOS-Plus, SDHC, MAXUSB.** No radio on this part, and no display,
  filesystem or USB task yet. Add them back if a task needs one.
- **Eclipse, the SBT and bitmap tools.** Of ADI's `Tools/` tree, only `Flash/flash.mk` is here:
  `max78002.mk` includes it unconditionally, so a build cannot start without it.

## Building an application

```sh
max78002-build [-o OUT_DIR] [-r RISCV_APP] [-n NAME] PROJECT [make args...]
```

`PROJECT` is laid out like an MSDK example: sources, and optionally a `project.mk`. The MSDK's own
per-project `Makefile` is always supplied from the SDK (it is marked *Don't edit this file!*), so a
project never carries a stale copy. Outputs `NAME.elf`, `.hex`, `.bin` and `.map` in `OUT_DIR`.

**Dual core.** If `PROJECT` has a `riscv/` folder (or `-r` names one), it is built for the RISC-V
core and linked into the same `.elf`: the MSDK's `RISCV_LOAD=1`. The result is still one image, so
the bench flashes and scans it exactly like an Arm-only one.

**The Arm code must start the RISC-V core**, with `MXC_SYS_RISCVRun()` (`mxc_sys.h`). The startup code
does not: without the call the image builds, flashes and runs, and the RISC-V half silently never
does (measured on the kit, both ways). The `dualcore` template makes the call, and its RISC-V half
counts in a semaphore mailbox that the Arm half prints, so the console shows both cores running.

```sh
max78002-build -o out /opt/msdk-templates/dualcore     # Arm + RISC-V, one .elf
```

**Settings go in `project.mk`, not on the command line.** `max78002-build` appends `TARGET`,
`BOARD`, `PROJECT` and the `RISCV_*` settings to the project's `project.mk`. A command-line
assignment would reach every sub-make through `MAKEFLAGS`, and the MSDK builds its libraries in
sub-makes: `RISCV_LOAD=1` there makes the PeriphDriver library's sub-make try to build the RISC-V app
from inside the library build. Pass extra `make args` only for things a library build may also see.

## The bench's firmware check

`max78002-build` ends by running `firmware-scan max7800x` on the `.elf`, and keeps nothing if the
bench would refuse to flash it. The bench has no spare board.

`max7800x` refuses an image that can open the MAX78002's **flash info block** (the part's trim and
security settings) — the ACNTL unlock sequence of `MXC_FLC_RevA_UnlockInfoBlock()`:

- **Any one of the three keys is enough.** GCC 14.3 at `-Og` loads the first key from the literal
  pool and *derives* the second from it with `add.w`/`sub.w`/`subw`, so the second never appears in
  the image. Requiring all three would let it through.
- **RISC-V code is checked too.** RISC-V builds a 32-bit constant with `lui` + `addi` and uses no
  literal pool, so the check also decodes those pairs. Without that, a dual-core image whose RISC-V
  half opens the info block is flashed: measured, with the `rv-scan-canary` template.
- **Reading the serial number is refused as well.** `MXC_SYS_GetUSN()` unlocks the block just to
  read it, and that can't be told apart from a write: the keys sit in the unlock function's own
  literal pool whoever calls it. A task must not call `MXC_SYS_GetUSN()`.

## The MAX78002 EV Kit

| | |
|---|---|
| `TARGET` / `BOARD` | `MAX78002` / `EvKit_V1` |
| Arm core | Cortex-M4F; boots on the ISO at **60 MHz** (IPO 120 MHz, IPLL 100 MHz) |
| RISC-V core | RV32IMC, ilp32; loaded and started by the Arm core |
| Console | UART0 through the FT231X on CN2, 115200 8N1 |
| LEDs | `LED1`, `LED2` |
| Flash | `0x10000000`, 2.5 MB (`0x280000`), 8 kB pages |

## Smoke test

`max78002-smoke-test` builds the `hello` and `dualcore` templates, two MSDK examples (`GPIO`,
`Hello_World`), and `hello` again with a Python venv first on `PATH` (as in a grader). It then builds
two **canaries that must be refused** — firmware that opens the info block, written once in Arm code
and once in RISC-V code — and fails if either gets through, or fails to build for any reason other
than the check refusing it (a build error would otherwise look like a working check).

## Build

```sh
docker build -t msdk-max78002 .
docker run --rm msdk-max78002 max78002-smoke-test
```
