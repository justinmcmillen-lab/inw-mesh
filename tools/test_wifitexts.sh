#!/bin/sh
# Texts over Wi-Fi on a computer: sh tools/test_wifitexts.sh   (after one firmware build, for ArduinoJson)
set -e
cd "$(dirname "$0")/.."
D="$(mktemp -d)"; trap 'rm -rf "$D"' EXIT
cp src/wifitexts.cpp src/wifitexts.h src/voicerec.cpp src/voicerec.h src/voice_util.h src/terminus.h "$D"
for h in Arduino.h SD.h SPIFFS.h app.h backlight.h dataio.h netwifi.h notify.h ui.h history.h audio_jingle.h logstore.h node.h; do echo '#include "stubs.h"' > "$D/$h"; done
cp tools/test_wifitexts.cpp "$D/stubs.h"; cp tools/test_wifitexts.cpp "$D/main.cpp"
F="-std=c++17 -g -fsanitize=address,undefined -I$D -I.pio/libdeps/t-lora-pager/ArduinoJson/src -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0"
c++ $F -c "$D/wifitexts.cpp" -o "$D/a.o" & A=$!
c++ $F -c "$D/voicerec.cpp" -o "$D/c.o" & C=$!
c++ $F -DTEST_MAIN -c "$D/main.cpp" -o "$D/b.o"
wait $A; wait $C
c++ $F "$D/a.o" "$D/b.o" "$D/c.o" -o "$D/t" && "$D/t"
