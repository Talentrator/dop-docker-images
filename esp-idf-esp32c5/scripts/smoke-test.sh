#!/usr/bin/env bash
# esp32c5-smoke-test: build ESP32-C5 firmware the ways a task will.
#   - the hello template (USB Serial/JTAG console) and led (the kit's RGB LED through led_strip)
#   - IDF examples: hello_world, Wi-Fi station (links the Wi-Fi and PHY blobs), NimBLE peripheral
#     (the BLE controller), and an LP-core program (the second, low-power core)
#   - an 802.15.4 project (the radio Zigbee and Thread use)
#   - hello again with a Python venv first on PATH (as in a grader)
# Prints PASS/FAIL per build and exits non-zero on any failure.
set -uo pipefail

T=/opt/esp/templates
E=$IDF_PATH/examples
work=$(mktemp -d /tmp/esp32c5-smoke-XXXX)
trap 'rm -rf -- "${work:?}"' EXIT
names=()

try() {   # try NAME PROJECT [CHECK]: builds in the background, three at a time
  local name=$1 project=$2 out="$work/out-$1" check=${3:-}
  names+=("$name")
  while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done
  ( [ -z "${PATH_FIRST:-}" ] || eval "$PATH_FIRST"
    esp32c5-build -o "$out" "$project" > "$work/$name.log" 2>&1 \
      && [ -n "$(find "$out" -name '*.bin' ! -name '*.app.bin' -size +16k)" ] \
      && { [ -z "$check" ] || eval "$check"; } \
      && touch "$work/$name.ok" ) &
}

try hello        $T/hello
try led          $T/led
try hello_world  $E/get-started/hello_world
try wifi_station $E/wifi/getting_started/station
try nimble_bleprph $E/bluetooth/nimble/bleprph
try lp_core      $E/system/ulp/lp_core/gpio
cp -r $T/hello "$work/radio"
cat > "$work/radio/main/main.c" <<'C'
#include "esp_ieee802154.h"
void app_main(void) { esp_ieee802154_enable(); esp_ieee802154_set_channel(15); esp_ieee802154_receive(); }
C
echo 'idf_component_register(SRCS "main.c" REQUIRES ieee802154)' > "$work/radio/main/CMakeLists.txt"
try radio        "$work/radio"

python3 -m venv "$work/venv"
PATH_FIRST='export PATH="$work/venv/bin:$PATH" VIRTUAL_ENV="$work/venv"' try hello_venv $T/hello
wait

pass=() fail=()
for name in "${names[@]}"; do
  if [ -f "$work/$name.ok" ]; then pass+=("$name"); else fail+=("$name"); echo "==== $name"; tail -40 "$work/$name.log"; fi
done
echo "PASS (${#pass[@]}): ${pass[*]}"
echo "FAIL (${#fail[@]}): ${fail[*]:-}"
[ ${#fail[@]} -eq 0 ]
