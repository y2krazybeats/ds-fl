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
rm -rf /tmp/simsd && mkdir -p /tmp/simsd && cp -r "$BASE/dsfl" /tmp/simsd/dsfl
mkdir -p /tmp/sim && rm -f /tmp/sim/*
sed -i "s/^skin=.*/skin=${SKIN:-0}/" /tmp/simsd/dsfl/settings.txt
SCENE="$NAME" timeout 900 /tmp/simbin > /tmp/sim/log.txt 2>&1 || true
ls /tmp/sim/*.ppm 2>/dev/null | wc -l
