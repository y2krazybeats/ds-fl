#!/bin/bash
set -e
cd "$(dirname "$0")/.."
NAME="${1:?scene name}"
BASE=/tmp/scenebase
if [ ! -d "$BASE/dsfl/rompler" ]; then
  rm -rf "$BASE" && mkdir -p "$BASE"
  cp -r /tmp/simsd/dsfl "$BASE/dsfl"
  rm -rf "$BASE/dsfl/projects" "$BASE/dsfl/exports" "$BASE/dsfl/bounces" "$BASE/dsfl/chops" "$BASE/dsfl/recordings" "$BASE/dsfl/recent.txt"
  mkdir -p "$BASE/dsfl/projects" "$BASE/dsfl/samples"
  printf 'fast=0\nsynthvoices=4\nmetro=0\nautosave=0\nknob=1\ncountin=1\nskin=0\nvis=0\n' > "$BASE/dsfl/settings.txt"
  cp "assets/kits/Y2KRAZY Vol 1/demo.wav" "$BASE/dsfl/samples/Loop 150.wav"
fi
LOOSE="$BASE/dsfl/kits/Downloaded Kit" V2="assets/kits/Y2KRAZY Vol 2"
if [ ! -d "$LOOSE" ]; then
  mkdir -p "$LOOSE/Kicks" "$LOOSE/808s" "$LOOSE/Snares" "$LOOSE/Claps" "$LOOSE/Hi Hats" "$LOOSE/Open Hats" "$LOOSE/Percs" "$LOOSE/FX"
  cp "$V2/01 Kick - boom bap kick.wav" "$LOOSE/Kicks/BOOM BAP KICK.wav"
  cp "$V2/02 808 - DSLDrop.wav" "$LOOSE/808s/DSL Drop.wav"
  cp "$V2/10 808 2 - Overload.wav" "$LOOSE/808s/Overload.wav"
  cp "$V2/03 Snare - ErrorClap.wav" "$LOOSE/Snares/Error.wav"
  cp "$V2/04 Clap - DangerFlip.wav" "$LOOSE/Claps/Danger Flip.wav"
  cp "$V2/05 Hat - DSLight2.wav" "$LOOSE/Hi Hats/DS Light.wav"
  cp "$V2/06 OpenHat - FXpath.wav" "$LOOSE/Open Hats/FX Path.wav"
  cp "$V2/07 Perc - Congaa.wav" "$LOOSE/Percs/Conga.wav"
  cp "$V2/16 FX - Crunked.wav" "$LOOSE/FX/Crunked.wav"
fi
rm -rf /tmp/simsd && mkdir -p /tmp/simsd && cp -r "$BASE/dsfl" /tmp/simsd/dsfl
[ -n "$PRELOAD" ] && cp -r "$PRELOAD"/. /tmp/simsd/dsfl/
mkdir -p /tmp/sim && rm -f /tmp/sim/*
sed -i "s/^skin=.*/skin=${SKIN:-0}/" /tmp/simsd/dsfl/settings.txt
SCENE="$NAME" timeout 900 /tmp/simbin > /tmp/sim/log.txt 2>&1 || true
ls /tmp/sim/*.ppm 2>/dev/null | wc -l
