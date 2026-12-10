#!/bin/bash
set -e
cd "$(dirname "$0")/.."
rm -rf /tmp/scenes && mkdir -p /tmp/scenes
bad=0
for sc in ${SCENES:-swing auto chop rec export cook lid kits cutcopy}; do
  bash tests/run_scene.sh "$sc" > /dev/null
  mkdir -p "/tmp/scenes/$sc"
  cp /tmp/sim/*.ppm /tmp/sim/log.txt "/tmp/scenes/$sc/" 2>/dev/null || true
  cut=$(sort -u /tmp/sim/cut.txt 2>/dev/null | wc -l)
  ov=$(cat /tmp/sim/overlap.txt 2>/dev/null | wc -l)
  [ -f /tmp/sim/cut.txt ] && cp /tmp/sim/cut.txt "/tmp/scenes/$sc/"
  [ -f /tmp/sim/overlap.txt ] && cp /tmp/sim/overlap.txt "/tmp/scenes/$sc/"
  echo "scene $sc: $(ls /tmp/scenes/$sc/*.ppm | wc -l) screens, text cut short: $cut, overlaps: $ov"
  bad=$((bad + cut + ov))
done
exit $((bad > 0))
