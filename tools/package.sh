#!/bin/bash
set -e
cd "$(dirname "$0")/.."
V="${1:?version, e.g. v1.0.0}"
LIB="${2:-library}"
OUT="${3:-builds/released}"
D="$(mktemp -d)/DS-FL-$V"
mkdir -p "$D/dsfl/samples"
cp DS-FL.nds "$D/dsfl/"
cp -r "$LIB/rompler" "$D/dsfl/"
cp -r assets/kit assets/kits "$D/dsfl/"
printf 'Put your WAV samples here.\r\n' > "$D/dsfl/samples/put your sounds here.txt"
sed 's/$/\r/' "docs/HOW TO INSTALL.txt" > "$D/HOW TO INSTALL.txt"
if [ -f DS-FL.cia ]; then
  mkdir -p "$D/3DS"
  cp DS-FL.cia "$D/3DS/DS-FL.cia"
fi
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
rm -f "$OUT/DS-FL-$V.zip"
(cd "$(dirname "$D")" && TZ=UTC zip -qrX "$OUT/DS-FL-$V.zip" "DS-FL-$V")
rm -f "$OUT/DS-FL-sd.zip"
(cd "$D" && TZ=UTC zip -qrX "$OUT/DS-FL-sd.zip" dsfl)
rm -rf "$(dirname "$D")"
ls -la "$OUT"
