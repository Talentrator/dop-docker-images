#!/usr/bin/env bash
# stm32u3-smoke-test: build NUCLEO-U385RG-Q firmware the ways a task will.
#   - the hello template (CMake, stm32u3_firmware)
#   - ST examples as they are: HAL (UART printf, GPIO), LL (USART VCP)
#   - the display shield template (gfx), a ThreadX and a USB (USBX) application
#   - hello again with a Python venv first on PATH (as in a grader)
# Prints PASS/FAIL per build and exits non-zero on any failure.
set -uo pipefail

P=$STM32CUBEU3/Projects/NUCLEO-U385RG-Q
work=$(mktemp -d /tmp/stm32u3-smoke-XXXX)
trap 'rm -rf "$work"' EXIT
pass=() fail=()

try() {   # try NAME PROJECT [expected .elf]
  local name=$1 project=$2 out="$work/out-$1"
  echo "==== $name"
  if stm32u3-build -o "$out" "$project" > "$work/$name.log" 2>&1 \
     && [ -n "$(find "$out" -name '*.hex' -size +1k)" ] && [ -n "$(find "$out" -name '*.elf')" ]; then
    pass+=("$name"); arm-none-eabi-size "$out"/*.elf | tail -1
  else
    fail+=("$name"); tail -30 "$work/$name.log"
  fi
}

try hello              /opt/st/templates/hello
try gfx                /opt/st/templates/gfx
try uart_printf        $P/Examples/UART/UART_Printf
try gpio_iotoggle      $P/Examples/GPIO/GPIO_IOToggle
try ll_usart_vcp       $P/Examples_LL/USART/USART_Communication_Tx_VCP_Init
try threadx            $P/Applications/ThreadX/Tx_Thread_Creation
try usbx_cdc_acm       $P/Applications/USBX/Ux_Device_CDC_ACM

echo "==== hello with a venv first on PATH"
python3 -m venv "$work/venv"
( PATH="$work/venv/bin:$PATH"; try_out="$work/out-venv"
  stm32u3-build -o "$try_out" /opt/st/templates/hello > "$work/venv.log" 2>&1 && [ -f "$try_out/hello.hex" ] ) \
  && pass+=(hello_venv) || { fail+=(hello_venv); tail -30 "$work/venv.log"; }

# firmware-scan, the bench's firmware check: an image holding a stm32 lock constant is refused
python3 -c 'import struct, sys; open(sys.argv[1], "wb").write(bytes(64) + struct.pack("<I", 0x08192A3B) + bytes(64))' "$work/locks.bin"
if firmware-scan stm32 "$work/locks.bin" 2>/dev/null; then fail+=(firmware_scan_refuses); else pass+=(firmware_scan_refuses); fi

echo
echo "PASS (${#pass[@]}): ${pass[*]}"
echo "FAIL (${#fail[@]}): ${fail[*]:-}"
[ ${#fail[@]} -eq 0 ]
