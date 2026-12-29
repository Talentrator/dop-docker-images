"""Refuse firmware that could lock a bench board for good, before it is flashed.

A board program calls this first thing in `flash()`, on the exact bytes it was handed:

    firmware_scan.check(firmware, name, "stm32", error=bench.BenchError)

The image is decoded to the bytes it would write (Intel HEX, Motorola S-record, ELF, UF2,
or a raw binary), and searched for the constants a program needs to reach a chip's
irreversible security features: the key that unlocks a STM32's option bytes, the EFR32
Secure Engine commands that disable device erase or program its OTP, the RP2350 boot ROM's
OTP access. Each is looked for as a 32-bit word in a literal pool and as a Thumb-2 MOVW/MOVT pair, the
two ways a Cortex-M compiler loads a constant (Rule.stores also follows a base address to a store
at an offset); and, for a chip with a RISC-V core
(RISCV_FAMILIES), as a RISC-V lui/addi pair too. A hit refuses the flash
with `error`, so nothing reaches the board.

This catches firmware that uses these features through the SDK or its register names, which
is how they get used by mistake. Firmware written to hide them (keys computed at run time)
would get through. The constants come from the SDK headers in the boards' toolchain images.
"""

from __future__ import annotations

import os
import struct
from array import array
from dataclasses import dataclass, field


@dataclass(frozen=True)
class Rule:
    what: str                               # what the firmware would be able to do, for the message
    all_of: tuple[int, ...] = ()            # 32-bit constants that must all be present
    any_of: tuple[int, ...] = ()            # 32-bit constants, any one of which is enough
    any16: tuple[int, ...] = field(default=())  # 16-bit constants (MOVW, or a word holding only it)
    # words that mark an occurrence as the SDK's own harmless use when one is this close to it
    benign_near: tuple[int, ...] = field(default=())
    near: int = 16                          # bytes: the same literal pool
    # (base, offset): a write to base+offset, for a register whose own address never shows because the
    # compiler loads its peripheral's base and stores at an offset, and that base has harmless uses too
    stores: tuple[tuple[int, int], ...] = field(default=())


RULES: dict[str, list[Rule]] = {
    # STM32H5 / U5 HAL: FLASH_OPT_KEY1/2 (H5), FLASH_OPTKEY1/2 (U5), both written to OPTKEYR to
    # unlock the option bytes: read-out protection, product state, write protection. Either key
    # is enough: GCC stores KEY1 and makes KEY2 as KEY1 + 0x44444444 (seen in HAL_FLASH_OB_Unlock).
    # Every STM32H5 image unlocks them once in CMSIS SystemInit (system_stm32h5xx.c), only to finish
    # an option-byte change a reset interrupted. That use shares SystemInit's literal pool with the
    # PLLxDIVR reset value 0x01010280 and the RCC_CR mask 0xFAE2EAFB, 8 bytes away at -Os and -Og;
    # an unlock anywhere else has its own pool, without them.
    "stm32": [
        Rule("unlocks the STM32 option bytes (FLASH_OPTKEY1 / FLASH_OPTKEY2), which set read-out "
             "protection and the product state, and can lock the chip for good",
             any_of=(0x08192A3B, 0x4C5D6E7F), benign_near=(0x01010280, 0xFAE2EAFB)),
    ],
    # STM32WB0 HAL (stm32wb0x_hal_flash.h): HAL_FLASHEx_Protection_Config sets read-out protection
    # with the KEYWRITE command, after loading FLASH_DATAKEY2/3 into FLASH->DATA2/3 for every level.
    # (FLASH_KEY1/2, 0xAAAAAAAA and 0xABACABAD, are too common to look for.) OTP writes are not
    # caught: their command is the single byte FLASH_CMD_OTPWRITE.
    "stm32wb0": [
        Rule("sets the STM32WB0's read-out protection (FLASH_DATAKEY2 / FLASH_DATAKEY3 with the KEYWRITE "
             "command), which can lock debug access to the chip", any_of=(0xC7EF584D, 0xB3A21096)),
    ],
    # Silicon Labs SE Manager (sli_se_manager_internal.h): the Secure Engine commands that can't
    # be undone. A debug lock alone is left alone: the self-test recovers it with a DCI erase,
    # unless device erase has been disabled, which is the first rule here.
    "efr32": [
        Rule("disables the Secure Engine's device erase (SLI_SE_COMMAND_DEVICE_ERASE_DISABLE), "
             "after which a debug-locked chip can never be recovered",
             any_of=(0x43100000,)),
        Rule("programs the Secure Engine's OTP: secure boot and tamper settings "
             "(SLI_SE_COMMAND_INIT_OTP)", any_of=(0xFF000001,)),
        Rule("writes an immutable key into the Secure Engine's OTP "
             "(SLI_SE_COMMAND_INIT_PUBKEY / INIT_PUBKEY_SIGNATURE / INIT_AES_128_KEY)",
             any_of=(0xFF070001, 0xFF090001, 0xFF0B0001)),
    ],
    # pico-sdk bootrom_constants.h: ROM_FUNC_OTP_ACCESS = ROM_TABLE_CODE('O', 'A'), the boot ROM
    # function that writes OTP: secure boot, debug disable, USB boot disable are all OTP fuses.
    "rp2350": [
        Rule("calls the boot ROM's OTP access (ROM_FUNC_OTP_ACCESS, rom_func_otp_access), which "
             "can burn OTP fuses that turn on secure boot or turn off debug or USB boot for good",
             any16=(0x414F,)),
    ],
    # Analog Devices MSDK (flc_reva.c, MXC_FLC_RevA_UnlockInfoBlock): the ACNTL unlock sequence
    # 0x3A7F5CA3, 0xA1E34F20, 0x9608B2C1, written to FLC->actrl, opens the flash info block, which
    # holds the part's trim and security settings. Any one key is enough, as for stm32 above: GCC
    # 14.3 at -Og loads the first from the literal pool and makes the second from it with
    # add.w/sub.w/subw, so the second never appears in the image at all.
    # The MAX78002's RISC-V core shares the memory map, so a dual-core image (RISCV_LOAD=1) can
    # carry this in RISC-V code; that is why _constants() also decodes lui/addi.
    # MXC_SYS_GetUSN() unlocks the block too, only to read the serial number, and its use can't
    # be told apart: the keys sit in the unlock function's own literal pool whoever calls it. So
    # an image that reads the USN is refused as well.
    "max7800x": [
        Rule("unlocks the MAX78002 flash info block (the ACNTL unlock sequence, also used by "
             "MXC_SYS_GetUSN), which holds the chip's trim and security settings and can leave it "
             "unusable", any_of=(0x3A7F5CA3, 0xA1E34F20, 0x9608B2C1)),
    ],
    # nRF91: UICR.ERASEPROTECT (0x00FF8030) blocks the full chip erase that recovers a kit whose debug
    # port is locked: with both set, the chip can never be flashed again. `NRF_UICR_S->ERASEPROTECT = x`
    # compiles to a load of the UICR's base and a store at +0x30 (GCC 14.3, -O0 to -O2), so that is
    # looked for besides the register's own address, which nrfx_nvmc_word_write() is given. The base
    # alone is harmless: every image's startup code reads the UICR through it.
    # The nRF52840 has no such register: its chip erase always works.
    "nrf91": [
        Rule("uses the nRF91's UICR.ERASEPROTECT, which can block the chip erase that recovers a locked kit",
             any_of=(0x00FF8030,), stores=((0x00FF8000, 0x30),)),
    ],
    # ESP32 family: the eFuse controller burns fuses only after 0x5A5A (EFUSE_WRITE_OP_CODE) is written to
    # EFUSE_CONF. ESP-IDF's esp_efuse_write_*(), and secure boot, flash encryption, NVS-key and
    # anti-rollback code that burns fuses, all go through it; IDF links that code only into firmware that
    # can burn one, so hello world, Wi-Fi and Bluetooth builds don't hold the value. The boot ROM's own
    # ets_efuse_program() and ets_efuse_write_key() are looked for by address.
    "esp32s3": [
        Rule("burns the ESP32-S3's eFuses, which can't be undone: they hold secure boot, flash encryption and "
             "the switches that turn off USB, JTAG and download mode",
             any_of=(0x00005A5A, 0x40001E9C, 0x40001EB4)),
    ],
    "esp32c5": [
        Rule("burns the ESP32-C5's eFuses, which can't be undone: they hold secure boot, flash encryption and "
             "the switches that turn off USB, JTAG and download mode",
             any_of=(0x00005A5A, 0x4000082C, 0x40000834)),
    ],
}

# Families whose images can carry RISC-V code, so _constants() also decodes lui/addi for them.
# Only there: on an Arm-only chip that pass could only add false hits, never real ones (a halfword
# pair in Thumb code can happen to decode as `lui x, 0x43100`, which is efr32's 0x43100000).
RISCV_FAMILIES = {"max7800x", "esp32c5"}


# -- decoding ----------------------------------------------------------------------------------

def segments(firmware: bytes, name: str = "") -> list[tuple[int, bytes]]:
    """The (address, bytes) the image would write, whatever its format."""
    if firmware[:4] == b"\x7fELF":
        return _elf(firmware)
    if len(firmware) >= 512 and firmware[:8] == b"UF2\n\x57\x51\x5d\x9e":
        return _uf2(firmware)
    head = firmware[:64].lstrip()
    if head[:1] == b":":
        return _ihex(firmware)
    if head[:1] == b"S" and head[1:2] in b"0123456789":
        return _srec(firmware)
    return [(0, firmware)]


def _merge(chunks: list[tuple[int, bytes]]) -> list[tuple[int, bytes]]:
    out: list[tuple[int, bytearray]] = []
    for addr, data in sorted(chunks):
        if out and out[-1][0] + len(out[-1][1]) == addr:
            out[-1][1].extend(data)
        else:
            out.append((addr, bytearray(data)))
    return [(a, bytes(d)) for a, d in out]


def _ihex(firmware: bytes) -> list[tuple[int, bytes]]:
    base, chunks = 0, []
    for line in firmware.decode("ascii", errors="replace").splitlines():
        line = line.strip()
        if not line.startswith(":"):
            continue
        try:
            rec = bytes.fromhex(line[1:])
        except ValueError:
            continue
        if len(rec) < 5:
            continue
        n, off, kind, data = rec[0], (rec[1] << 8) | rec[2], rec[3], rec[4:4 + rec[0]]
        if kind == 0x00:
            chunks.append((base + off, data[:n]))
        elif kind == 0x02 and len(data) >= 2:
            base = ((data[0] << 8) | data[1]) << 4
        elif kind == 0x04 and len(data) >= 2:
            base = ((data[0] << 8) | data[1]) << 16
        elif kind == 0x01:
            break
    return _merge(chunks)


def _srec(firmware: bytes) -> list[tuple[int, bytes]]:
    chunks = []
    for line in firmware.decode("ascii", errors="replace").splitlines():
        line = line.strip()
        if len(line) < 4 or line[0] != "S" or line[1] not in "123":
            continue
        try:
            rec = bytes.fromhex(line[2:])
        except ValueError:
            continue
        alen = {"1": 2, "2": 3, "3": 4}[line[1]]
        addr = int.from_bytes(rec[1:1 + alen], "big")
        chunks.append((addr, rec[1 + alen:rec[0]]))        # count covers address, data, checksum
    return _merge(chunks)


def _elf(firmware: bytes) -> list[tuple[int, bytes]]:
    if firmware[4] != 1 or firmware[5] != 1:                # 32-bit, little-endian: every board here
        return [(0, firmware)]
    phoff, = struct.unpack_from("<I", firmware, 28)
    phentsize, phnum = struct.unpack_from("<HH", firmware, 42)
    chunks = []
    for i in range(phnum):
        p_type, p_offset, _vaddr, p_paddr, p_filesz = struct.unpack_from("<5I", firmware, phoff + i * phentsize)
        if p_type == 1 and p_filesz:                        # PT_LOAD: written at its load address
            chunks.append((p_paddr, firmware[p_offset:p_offset + p_filesz]))
    return _merge(chunks) or [(0, firmware)]


def _uf2(firmware: bytes) -> list[tuple[int, bytes]]:
    chunks = []
    for off in range(0, len(firmware) - 511, 512):
        m0, m1, flags, addr, size = struct.unpack_from("<5I", firmware, off)
        if m0 != 0x0A324655 or m1 != 0x9E5D5157 or flags & 0x1 or size > 476:   # bad block, or "not main flash"
            continue
        chunks.append((addr, firmware[off + 32:off + 32 + size]))
    return _merge(chunks)


# -- searching ---------------------------------------------------------------------------------

def _constants(addr: int, data: bytes, wanted32: set[int], wanted16: set[int],
               riscv: bool = False) -> dict[int, list[int]]:
    """Where the code loads each wanted constant: every address it is found at."""
    found: dict[int, list[int]] = {}
    # literal-pool words, 4-byte aligned in memory
    start = (-addr) % 4
    words = array("I")
    words.frombytes(data[start:start + (len(data) - start) // 4 * 4])
    for i, w in enumerate(words):
        if w in wanted32 or w in wanted16:
            found.setdefault(w, []).append(addr + start + 4 * i)
    # Thumb-2 MOVW/MOVT (T3/T1): imm16 = imm4:i:imm3:imm8, halfword aligned
    start = addr % 2
    hw = array("H")
    hw.frombytes(data[start:start + (len(data) - start) // 2 * 2])
    movw: dict[int, tuple[int, int]] = {}                   # register -> (imm16, halfword index)
    for i in range(len(hw) - 1):
        a = hw[i]
        op = a & 0xFBF0
        if op != 0xF240 and op != 0xF2C0:
            continue
        b = hw[i + 1]
        if b & 0x8000:
            continue
        imm = ((a & 0x000F) << 12) | ((a & 0x0400) << 1) | ((b & 0x7000) >> 4) | (b & 0x00FF)
        rd = (b >> 8) & 0xF
        where = addr + start + 2 * i
        if op == 0xF240:                                    # MOVW rd, #imm
            movw[rd] = (imm, i)
            if imm in wanted16:
                found.setdefault(imm, []).append(where)
        else:                                               # MOVT rd, #imm, after its MOVW
            lo = movw.get(rd)
            if lo and i - lo[1] <= 16:
                v = (imm << 16) | lo[0]
                if v in wanted32:
                    found.setdefault(v, []).append(where)
    # RV32 lui(+addi): how RISC-V builds a 32-bit constant. It uses no literal pool, so without
    # this a RISC-V payload inside a dual-core image would carry a key the two passes above miss.
    # Stepped by halfwords, not words: with compressed instructions a 32-bit instruction is only
    # halfword-aligned. Its low two bits are 11; a compressed one's are not.
    if not riscv:
        return found
    lui: dict[int, tuple[int, int]] = {}                    # register -> (imm20<<12, halfword index)
    for i in range(len(hw) - 1):
        w = hw[i] | (hw[i + 1] << 16)
        if (w & 3) != 3:                                    # 16-bit compressed instruction
            c = hw[i]
            rd = (c >> 7) & 0x1F
            if c & 0xE003 == 0x6001 and rd not in (0, 2):   # C.LUI rd, imm6: small upper parts (0x5A5A's 6)
                up = (c >> 2) & 0x1F
                if c & 0x1000:
                    up |= 0xFFFE0
                if up:
                    lui[rd] = (up << 12, i)
            elif c & 0xE003 == 0x0001 and rd:               # C.ADDI rd, imm6
                hi = lui.get(rd)
                if hi and i - hi[1] <= 16:
                    imm = (c >> 2) & 0x1F
                    v = (hi[0] + imm - (0x20 if c & 0x1000 else 0)) & 0xFFFFFFFF
                    if v in wanted32:
                        found.setdefault(v, []).append(addr + start + 2 * i)
            continue
        op = w & 0x7F
        where = addr + start + 2 * i
        if op == 0x37:                                      # LUI rd, imm20
            up = w & 0xFFFFF000
            lui[(w >> 7) & 0x1F] = (up, i)
            if up in wanted32:                              # a constant whose low 12 bits are zero
                found.setdefault(up, []).append(where)
        elif op == 0x13 and (w >> 12) & 7 == 0:             # ADDI rd, rs1, imm12
            hi = lui.get((w >> 15) & 0x1F)
            if hi and i - hi[1] <= 16:
                imm = w >> 20
                if imm & 0x800:                             # imm12 is sign-extended, so the
                    imm -= 0x1000                           # assembler emits lui of (v+0x800)>>12
                v = (hi[0] + imm) & 0xFFFFFFFF
                if v in wanted32:
                    found.setdefault(v, []).append(where)
    return found


def _stores(addr: int, data: bytes, base: int, offset: int) -> list[int]:
    """Where Thumb code loads `base` into a register (from a literal pool, or MOVW/MOVT) and, within the
    next 64 halfwords, writes to [register + offset] or adds `offset` to it."""
    start = addr % 2
    hw = array("H")
    hw.frombytes(data[start:start + (len(data) - start) // 2 * 2])
    org = addr + start

    def literal(at: int) -> int | None:
        k = at - addr
        return int.from_bytes(data[k:k + 4], "little") if 0 <= k <= len(data) - 4 else None

    def loads(i: int) -> tuple[int, int | None] | None:
        """(register, value) if the instruction at i loads a constant from a literal pool or ends a MOVW/MOVT."""
        a, pc = hw[i], (org + 2 * i + 4) & ~3
        if a & 0xF800 == 0x4800:                            # LDR rt, [pc, #imm8*4]
            return (a >> 8) & 7, literal(pc + 4 * (a & 0xFF))
        if i + 1 < len(hw) and a in (0xF8DF, 0xF85F):       # LDR.W rt, [pc, #+/-imm12]
            b = hw[i + 1]
            return b >> 12, literal(pc + (b & 0xFFF) * (1 if a == 0xF8DF else -1))
        if i + 1 < len(hw) and a & 0xFBF0 == 0xF2C0 and not hw[i + 1] & 0x8000:     # MOVT, after its MOVW
            def imm(x: int, y: int) -> int:
                return ((x & 0xF) << 12) | ((x & 0x400) << 1) | ((y & 0x7000) >> 4) | (y & 0xFF)
            rd = (hw[i + 1] >> 8) & 0xF
            for k in range(i - 1, max(-1, i - 17), -1):
                if hw[k + 1] & 0x8000 or (hw[k + 1] >> 8) & 0xF != rd:
                    continue
                if hw[k] & 0xFBF0 == 0xF240:                # MOVW
                    return rd, (imm(a, hw[i + 1]) << 16) | imm(hw[k], hw[k + 1])
                if hw[k] & 0xFBFF == 0xF04F:                # MOV.W, for a low half such as 0x8000: 1bcdefgh rotated
                    c = imm(hw[k] & 0x400, hw[k + 1])
                    v, n = 0x80 | c & 0x7F, c >> 7
                    if n >= 8:
                        return rd, (imm(a, hw[i + 1]) << 16) | ((v >> n | v << (32 - n)) & 0xFFFF)
        return None

    out = []
    for i in range(len(hw)):
        got = loads(i)
        if got is None or got[1] != base:
            continue
        rn = got[0]
        for k in range(i + 1, min(i + 65, len(hw))):
            again = loads(k)
            if again is not None and again[0] == rn:
                break                                       # the register holds something else from here on
            a, b = hw[k], hw[k + 1] if k + 1 < len(hw) else 0
            if (rn < 8 and offset < 128 and a & 0xFFF8 == 0x6000 | (offset // 4) << 6 | rn << 3    # STR
                    or a == 0xF8C0 | rn and b & 0xFFF == offset                                    # STR.W
                    or rn < 8 and a == 0x3000 | rn << 8 | offset                                   # ADDS rn, #offset
                    or a in (0xF100 | rn, 0xF110 | rn, 0xF200 | rn) and b & 0xF0FF == offset):     # ADD.W, ADDW
                out.append(org + 2 * k)
                break
    return out


def findings(firmware: bytes, name: str, family: str) -> list[str]:
    """What the image would be able to do that can't be undone, one line each; empty if nothing."""
    rules = RULES[family]
    wanted32 = {c for r in rules for c in r.all_of + r.any_of + r.benign_near}
    wanted16 = {c for r in rules for c in r.any16}
    seen: dict[int, list[int]] = {}
    for addr, data in segments(firmware, name):
        for base, offset in {x for r in rules for x in r.stores}:
            seen.setdefault(base + offset, []).extend(_stores(addr, data, base, offset))
        for c, where in _constants(addr, data, wanted32, wanted16, family in RISCV_FAMILIES).items():
            seen.setdefault(c, []).extend(where)
    out = []
    for r in rules:
        marks = [m for b in r.benign_near for m in seen.get(b, [])]
        found = {c: w[0] for c, ws in seen.items()
                 if (w := [x for x in ws if not any(abs(x - m) <= r.near for m in marks)])}
        if r.all_of and all(c in found for c in r.all_of):
            hits = r.all_of
        else:
            hits = tuple(c for c in dict.fromkeys(r.any_of + r.any16 + tuple(b + o for b, o in r.stores)) if c in found)
            if not hits:
                continue
        where = ", ".join(f"{c:#010x} at {found[c]:#x}" for c in hits)
        out.append(f"it {r.what} ({where})")
    return out


def check(firmware: bytes, name: str, family: str, error: type[Exception] = ValueError) -> None:
    """Raise `error` if the image could lock the board for good; do nothing otherwise."""
    if family not in RULES:
        raise KeyError(f"no firmware rules for {family!r}: one of {', '.join(RULES)}")
    if os.environ.get("DOP_BENCH_SKIP_FIRMWARE_SCAN") == "1":
        return
    hits = findings(firmware, name, family)
    if hits:
        raise error(f"refused to flash {name}: " + "; ".join(hits) + ". The bench has no spare board, "
                    "so firmware that can do this is never flashed. If the task needs it, it can't run on the bench.")
