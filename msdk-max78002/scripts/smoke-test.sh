#!/usr/bin/env bash
# max78002-smoke-test: build MAX78002 firmware the ways a task will.
#   - the hello template (UART0 console on CN2, LED blink), Arm Cortex-M4F only
#   - the dualcore template: Arm + a RISC-V coprocessor app linked into one .elf
#   - two MSDK examples out of the image (GPIO, Hello_World)
#   - hello again with a Python venv first on PATH (as in a grader)
#   - two canaries that MUST be refused: firmware that opens the flash info block,
#     written once in Arm code and once in RISC-V code. A pass here would mean the
#     bench's firmware check no longer protects the only board there is.
# Prints PASS/FAIL per case and exits non-zero on any failure.
set -uo pipefail

T=/opt/msdk-templates
work=$(mktemp -d /tmp/max78002-smoke-XXXX)
trap 'rm -rf "$work"' EXIT
pass=() fail=()

try() {   # try NAME PROJECT [extra args...]
  local name=$1 project=$2; shift 2
  local out="$work/out-$name"
  echo "==== $name"
  if max78002-build -n "$name" -o "$out" "$project" "$@" > "$work/$name.log" 2>&1 \
     && [ -s "$out/$name.elf" ] && [ -s "$out/$name.bin" ]; then
    pass+=("$name"); grep -E '^\s+[0-9]+\s+[0-9]+\s+[0-9]+' "$work/$name.log" | tail -1
  else
    fail+=("$name"); tail -40 "$work/$name.log"
  fi
}

refuse() {   # refuse NAME PROJECT  - the build must FAIL, and keep nothing
  local name=$1 project=$2
  local out="$work/out-$name"
  echo "==== $name (must be refused)"
  if max78002-build -n "$name" -o "$out" "$project" > "$work/$name.log" 2>&1; then
    fail+=("$name: THE SCAN LET IT THROUGH")
    echo "!!! firmware-scan did not refuse $project - the bench would flash this" >&2
    tail -20 "$work/$name.log"
  elif [ -e "$out/$name.elf" ]; then
    fail+=("$name: refused but kept the output")
  elif ! grep -qi "refused to flash" "$work/$name.log"; then
    # it failed, but not because the scan caught it - a build error would otherwise
    # look exactly like a working safety net
    fail+=("$name: failed WITHOUT the scan refusing it")
    tail -20 "$work/$name.log"
  else
    pass+=("$name"); grep -i "refused to flash" "$work/$name.log" | head -2
  fi
}

try hello    "$T/hello"
try dualcore "$T/dualcore"
try sdk_gpio "$MAXIM_PATH/Examples/MAX78002/GPIO"
try sdk_hello "$MAXIM_PATH/Examples/MAX78002/Hello_World"

python3 -m venv "$work/venv" >/dev/null 2>&1 && PATH="$work/venv/bin:$PATH" try hello_venv "$T/hello"

refuse scan_canary    "$T/scan-canary"
refuse rv_scan_canary "$T/rv-scan-canary"

echo
echo "==== PASS (${#pass[@]}): ${pass[*]:-none}"
if [ ${#fail[@]} -gt 0 ]; then
  echo "==== FAIL (${#fail[@]}): ${fail[*]}"
  exit 1
fi
echo "==== all good"
