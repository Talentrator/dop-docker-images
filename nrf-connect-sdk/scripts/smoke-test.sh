#!/usr/bin/env bash
# ncs-smoke-test: build firmware for both DKs the ways a task will, and check that what the bench
# would refuse is refused here. Exits non-zero on any failure. Runs $JOBS builds at a time (4).
set -uo pipefail
T=/opt/ncs-templates; Z=$ZEPHYR_BASE/samples; N=$NCS_ROOT/nrf/samples
work=$(mktemp -d /tmp/ncs-smoke-XXXX); trap 'rm -rf "${work:?}"' EXIT
mkdir "$work/res"
say() { echo "$2" >"$work/res/$1"; }     # say NAME ok|WHY-IT-FAILED

try() {      # try NAME BOARD PROJECT: it builds
  if ncs-build -b "$2" -n "$1" -o "$work/out" "$3" >"$work/$1.log" 2>&1 && [ -s "$work/out/$1.hex" ]; then say "$1" ok
  else say "$1" "did not build"; fi
}
refuse() {   # refuse NAME BOARD PROJECT MESSAGE: ncs-build refuses it, with that message and nothing kept
  if ncs-build -b "$2" -n "$1" -o "$work/out" "$3" >"$work/$1.log" 2>&1; then say "$1" "LET THROUGH"
  elif grep -q "$4" "$work/$1.log" && [ ! -e "$work/out/$1.hex" ]; then say "$1" ok
  else say "$1" "failed for another reason"; fi
}
in_venv() { python3 -m venv "$work/venv" && PATH="$work/venv/bin:$PATH" try "$@"; }

# a non-secure nRF9151 app with the board's default flash layout and no bootloader can't boot
mkdir "$work/plain" "$work/by_addr"
cp -r "$T/hello/CMakeLists.txt" "$T/hello/prj.conf" "$T/hello/src" "$work/plain/"
cp -r "$T/scan-canary/." "$work/by_addr/"
sed -i '1i #define CANARY_BY_ADDRESS 0x00FF8030' "$work/by_addr/src/main.c"

names=()
run() { names+=("$2"); while [ "$(jobs -rp | wc -l)" -ge "${JOBS:-4}" ]; do wait -n; done; "$@" & }
run try     ble_52       nrf52840dk        "$Z/bluetooth/peripheral_hr"  # the SoftDevice Controller library links
run try     modem_91     nrf9151dk         "$N/cellular/at_client"       # the modem library links
run try     hello_91     nrf9151dk         "$T/hello"                    # with TF-M, non-secure
run try     hello_91s    nrf9151dk/nrf9151 "$T/hello"                    # secure only
run try     hello_52     nrf52840dk        "$T/hello"
run in_venv hello_venv   nrf52840dk        "$T/hello"                    # a grader's venv first on PATH
run refuse  no_boot      nrf9151dk         "$work/plain"    'boot into blank flash'
run refuse  scan_canary  nrf9151dk/nrf9151 "$T/scan-canary" 'ERASEPROTECT'
run refuse  scan_canary2 nrf9151dk/nrf9151 "$work/by_addr"  'ERASEPROTECT'
wait
# an image that writes the UICR, or past the end of flash
for a in nrf52840:0x10001208 nrf9151:0xFF8000 nrf52840:0x100000; do
  n=bad_$a; names+=("$n")
  python3 -c 'import sys; from intelhex import IntelHex as H; h = H(); h[0] = 1; h[int(sys.argv[1], 16)] = 0; h.write_hex_file(sys.argv[2])' "${a#*:}" "$work/bad.hex"
  if ncs-check-image "${a%:*}" "$work/bad.hex" 2>"$work/$n.log"; then say "$n" "LET THROUGH"
  elif grep -q 'the bench refuses it' "$work/$n.log"; then say "$n" ok; else say "$n" "failed for another reason"; fi
done

pass=() fail=()
for n in "${names[@]}"; do
  r=$(cat "$work/res/$n" 2>/dev/null || echo "no result")
  if [ "$r" = ok ]; then
    pass+=("$n"); echo "==== $n"; grep -E '^ +(FLASH|RAM):' "$work/$n.log" | tail -2; grep -E '^ncs-check-image' "$work/$n.log" | cut -c1-160
  else fail+=("$n: $r"); echo "==== $n: $r"; tail -40 "$work/$n.log"; fi
done
echo; echo "==== PASS (${#pass[@]}): ${pass[*]:-none}"
[ ${#fail[@]} -eq 0 ] || { echo "==== FAIL (${#fail[@]}): $(printf '%s; ' "${fail[@]}")"; exit 1; }
