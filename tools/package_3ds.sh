#!/bin/bash
# Build DS-FL for 3DS: DS-FL.3dsx (Homebrew Launcher / emulator) and DS-FL.cia (FBI).
# The .cia carries the default sounds in its romfs; the app copies them to sdmc:/dsfl on first run.
# Usage: tools/package_3ds.sh [library-dir]   (needs Docker; uses the devkitpro/devkitarm image)
set -e
cd "$(dirname "$0")/.."
LIB="${1:-library}"
R=build3ds/romfs/dsfl
B=build3ds/bin

# Same layout as tools/package.sh.
rm -rf build3ds/romfs && mkdir -p "$R/samples"
if [ -d "$LIB/rompler" ]; then
  cp -r "$LIB/rompler" "$R/"
else
  Z=$(ls builds/released/DS-FL-v*.zip 2>/dev/null | sort -V | tail -1)
  [ -n "$Z" ] || { echo "No $LIB/rompler and no release zip: build it with tools/sounds/gm.py"; exit 1; }
  echo "Rompler taken from $Z"
  T=$(mktemp -d) && unzip -q "$Z" '*/dsfl/rompler/*' -d "$T" && cp -r "$T"/*/dsfl/rompler "$R/" && rm -rf "$T"
fi
cp -r assets/kit assets/kits "$R/"
printf 'Put your WAV samples here.\r\n' > "$R/samples/put your sounds here.txt"

# makerom and bannertool are not in the devkitARM image: fetch pinned releases once.
mkdir -p "$B"
if [ ! -x "$B/makerom" ]; then
  curl -fsSL -o "$B/m.zip" https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.19.0/makerom-v0.19.0-ubuntu_x86_64.zip
  unzip -o -q "$B/m.zip" -d "$B" && rm "$B/m.zip" && chmod +x "$B/makerom"
fi
if [ ! -x "$B/bannertool" ]; then
  curl -fsSL https://github.com/carstene1ns/3ds-bannertool/releases/download/1.2.3/bannertool-1.2.3-linux.tar.gz | tar xz -C "$B" --strip-components=1
  chmod +x "$B/bannertool"
fi

rm -f DS-FL.3dsx # romfs content isn't tracked by make
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD":/src -w /src devkitpro/devkitarm make -f Makefile.3ds -j"$(nproc)"

# These two binaries need a newer glibc than the Docker image has: run them on the host.
P=platform/3ds
"$B/bannertool" makebanner -i $P/banner.png -a $P/banner.wav -o build3ds/banner.bnr
"$B/makerom" -f cia -o DS-FL.cia -target t -exefslogo -elf build3ds/DS-FL.elf -rsf $P/dsfl.rsf \
  -icon build3ds/DS-FL.smdh -banner build3ds/banner.bnr -DAPP_ROMFS=build3ds/romfs
ls -la DS-FL.3dsx DS-FL.cia
