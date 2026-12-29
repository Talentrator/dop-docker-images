#!/usr/bin/env bash
# box3-smoke-test: build ESP32-S3-BOX-3 firmware the ways a task will.
#   - the hello, probe (I2C, PSRAM), lcd (ILI9342C) and audio (ES8311 + ES7210) templates
#   - a touch project (links esp_lcd_touch_gt911)
#   - a project with no sdkconfig.defaults (the board's defaults alone: 16 MB flash)
#   - IDF examples: hello_world and the Wi-Fi station (links the Wi-Fi and PHY blobs)
#   - audio again with a Python venv first on PATH (as in a grader)
# Prints PASS/FAIL per build and exits non-zero on any failure.
set -uo pipefail

T=/opt/esp/box3/templates
E=$IDF_PATH/examples
work=$(mktemp -d /tmp/box3-smoke-XXXX)
trap 'rm -rf -- "${work:?}"' EXIT
names=()

try() {   # try NAME PROJECT [CHECK]: builds in the background, three at a time
  local name=$1 project=$2 out="$work/out-$1" check=${3:-}
  names+=("$name")
  while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done
  ( [ -z "${PATH_FIRST:-}" ] || eval "$PATH_FIRST"
    box3-build -o "$out" "$project" > "$work/$name.log" 2>&1 \
      && [ -n "$(find "$out" -name '*.bin' ! -name '*.app.bin' -size +16k)" ] \
      && { [ -z "$check" ] || eval "$check"; } \
      && touch "$work/$name.ok" ) &
}

try hello        $T/hello
try lcd          $T/lcd
try probe        $T/probe
try audio        $T/audio
# the touch driver links (a call it can't drop)
cp -r $T/hello "$work/touch"
cat > "$work/touch/main/main.c" <<'C'
#include "esp_lcd_touch_gt911.h"
void app_main(void) { esp_lcd_touch_handle_t t = 0; esp_lcd_touch_config_t c = {0}; esp_lcd_touch_new_i2c_gt911(0, &c, &t); }
C
echo 'idf_component_register(SRCS "main.c" REQUIRES esp_lcd_touch_gt911)' > "$work/touch/main/CMakeLists.txt"
try touch        "$work/touch"
# the board's defaults reach a project without its own
mkdir -p "$work/bare"
cp -r $T/hello/. "$work/bare/"
mv "$work/bare/sdkconfig.defaults" "$work/bare-sdkconfig.defaults"
try bare_16mb    "$work/bare" 'grep -q -- "--flash_size 16MB" "$out/flash_args"'
try hello_world  $E/get-started/hello_world
try wifi_station $E/wifi/getting_started/station

python3 -m venv "$work/venv"
PATH_FIRST='export PATH="$work/venv/bin:$PATH" VIRTUAL_ENV="$work/venv"' try audio_venv $T/audio
wait

pass=() fail=()
for name in "${names[@]}"; do
  if [ -f "$work/$name.ok" ]; then pass+=("$name"); else fail+=("$name"); echo "==== $name"; tail -40 "$work/$name.log"; fi
done
echo "PASS (${#pass[@]}): ${pass[*]}"
echo "FAIL (${#fail[@]}): ${fail[*]:-}"
[ ${#fail[@]} -eq 0 ]
