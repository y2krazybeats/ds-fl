#!/bin/bash
set -e
cd "$(dirname "$0")/.."
# WIDE=1: 3DS layout (DSFL_WIDE), the sim dumps the 400x240 / 320x240 surfaces directly.
O=/tmp/simobj B=/tmp/simbin
[ "$WIDE" = 1 ] && SIMFLAGS="$SIMFLAGS -DDSFL_WIDE" O=/tmp/simwobj B=/tmp/simbin_wide
for f in source/*.c source/syrum/*.c; do
  [ "$WIDE" = 1 ] && [ $f = source/ui_ds.c ] && continue
  extra=""; [ "$(basename $f)" = main.c ] && extra="-Dmain=dsfl_main"
  gcc -std=gnu11 -O1 -g $SIMFLAGS -Wall -Wno-format-truncation -DDSFL_SIM $extra -Itests/stubs -Isource -c $f -o ${O}_$(echo $f | tr / _).o
done
gcc -std=gnu11 -O1 -g $SIMFLAGS -w -DDSFL_SIM -Itests/stubs -Isource -c tests/sim.c -o ${O}_sim.o
gcc $SIMFLAGS ${O}_*.o -lm -o $B && echo "BUILT $B"
