#!/bin/sh
# Voice notes on a computer: sh tools/test_voicenotes.sh   (after one firmware build, for ArduinoJson)
set -e
cd "$(dirname "$0")/.."
D="$(mktemp -d)"; trap 'rm -rf "$D"' EXIT
cp src/voicenotes.cpp src/voicenotes.h src/voice_util.h src/terminus.h src/wifitexts.h "$D"
for h in Arduino.h SD.h app.h audio_jingle.h dataio.h netwifi.h ui.h history.h; do echo '#include "stubs.h"' > "$D/$h"; done
cp tools/test_voicenotes.cpp "$D/stubs.h"; cp tools/test_voicenotes.cpp "$D/main.cpp"
F="-std=c++17 -g -fsanitize=address,undefined -I$D -I.pio/libdeps/t-lora-pager/ArduinoJson/src -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0"
c++ $F -c "$D/voicenotes.cpp" -o "$D/a.o"
c++ $F -DTEST_MAIN -c "$D/main.cpp" -o "$D/b.o"
c++ $F "$D/a.o" "$D/b.o" -o "$D/t" && "$D/t"
