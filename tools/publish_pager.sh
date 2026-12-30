#!/bin/sh
# Sign the last build and put it in this repo's GitHub release "pager", where the pager looks for updates.
#   sh tools/publish_pager.sh "what's new"         (add --dry-run to only make the files)
# The key: $OTA_KEY_FILE, or ~/.config/squatch-ota/signing-key.pem. Never commit or upload it.
set -eu
cd "$(dirname "$0")/.."
REPO=justinmcmillen-lab/inw-mesh
B=.pio/build/t-lora-pager/firmware.bin
V=$(sed -n 's/.*-D FW_VERSION=\\"\(.*\)\\".*/\1/p' platformio.ini | head -1)
[ -n "$V" ] && [ ${#V} -le 15 ] || { echo "version '$V' is empty or over 15 characters"; exit 1; }
grep -aq "\[INW\] boot $V" "$B" || { echo "the build isn't $V: build first"; exit 1; }
OUT=release/ota-$V; mkdir -p "$OUT"
cp "$B" "$OUT/squatch-pager-$V.bin"
OTA_SIGNING_KEY="$(cat "${OTA_KEY_FILE:-$HOME/.config/squatch-ota/signing-key.pem}")" \
  python3 tools/sign_ota.py "$OUT/squatch-pager-$V.bin" "$OUT/ota.json" "$V" "${1:-}"
[ "${2:-}" = --dry-run ] && { ls -l "$OUT"; exit 0; }
gh release view pager -R $REPO >/dev/null 2>&1 ||
  gh release create pager -R $REPO --target "$(git rev-parse HEAD)" --prerelease --title "Pager updates" \
    --notes "Homelab fork builds for one T-Lora Pager. The pager reads ota.json here."
gh release upload pager -R $REPO --clobber "$OUT/squatch-pager-$V.bin"     # the firmware first,
gh release upload pager -R $REPO --clobber "$OUT/ota.json"                 # then the file that announces it
