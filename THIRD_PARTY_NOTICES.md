# Third-party notices

DS-FL is licensed under the GNU General Public License v3.0 (see `LICENSE`). It is built with, or
ships with, the following third-party pieces. Their full license texts are in `licenses/`.

## Linked into DS-FL.nds

| Component | Use | License | Text |
|---|---|---|---|
| [BlocksDS](https://github.com/blocksds/sdk) libnds, startup code and default ARM7 core | DS/DSi system library | Zlib | `licenses/libnds.txt`, `licenses/BlocksDS-zlib.txt` |
| FatFs (in libnds) | SD card file system | FatFs license (BSD-1-Clause style) | `licenses/FatFs.txt` |
| [Maxmod](https://github.com/blocksds/maxmod) | audio streaming | ISC | `licenses/maxmod.txt` |
| [DSWifi](https://github.com/blocksds/dswifi) | Wi-Fi | MIT | `licenses/DSWifi.txt` |
| lwIP (in DSWifi) | TCP/IP for the Wi-Fi page | BSD-3-Clause | `licenses/lwIP.txt` |
| [picolibc](https://github.com/picolibc/picolibc) | C library | BSD-3-Clause and other permissive licenses | `licenses/picolibc.txt` |
| [Inter](https://github.com/rsms/inter) | the UI font, rasterised into `source/font_data.h` and `source/syrum/fonts.h`, and used by the Wi-Fi page | SIL Open Font License 1.1 | `licenses/Inter-OFL-1.1.txt` |
| [Montserrat](https://github.com/JulietaUla/Montserrat) | the Syrum wordmark, rasterised into `source/syrum/fonts.h` | SIL Open Font License 1.1 | `licenses/Montserrat-OFL-1.1.txt` |

## Linked into DS-FL.cia and DS-FL.3dsx (3DS)

The 3DS build uses the same sources and the same fonts as above, minus the DS libraries, plus:

| Component | Use | License | Text |
|---|---|---|---|
| [libctru](https://github.com/devkitPro/libctru) | 3DS system library (graphics, input, sound, SD card, sockets) | Zlib | `licenses/libctru.txt` |
| [newlib](https://sourceware.org/newlib/) (as shipped with devkitARM) | C library | BSD-style and other permissive licenses | `licenses/newlib.txt` |

The `.cia` also carries the General MIDI bank below and the drum kits, the same data as the DSi download.
Its HOME Menu assets come from this repo: `platform/3ds/icon.png` and `banner.png` are made from `icon.bmp`
(the banner text is set in DejaVu Sans Bold), and `banner.wav` is the kick and snare from `assets/kit`.

## Shipped as data (release download only)

| Component | Use | License | Text |
|---|---|---|---|
| TimGM6mb SoundFont by Tim Brechbill | the General MIDI instrument bank (`dsfl/rompler/General MIDI/`), converted by `tools/sounds/gm.py` | GPL-2.0 | `licenses/GPL-2.0.txt` |

The General MIDI bank is built from `TimGM6mb.sf2` (Debian/Ubuntu package `timgm6mb-soundfont`,
upstream: MuseScore). Run `python3 tools/sounds/gm.py /usr/share/sounds/sf2/TimGM6mb.sf2 out` to rebuild it
byte for byte.
