# DS-FL

A beat maker for the Nintendo DSi. Channel rack, piano roll, playlist, mixer, a wavetable synth and
my drum kits, all on a handheld from 2009. It runs as homebrew from TWiLight Menu++.

![DS-FL running in melonDS](docs/demo.gif)

I'm a producer and I wanted to make beats when I'm away from my PC, so I built the FL Studio
workflow I already know for the DSi I already had. It's inspired by FL Studio, but it isn't
affiliated with or endorsed by Image-Line.

## Download

Get `DS-FL-v1.1.0.zip` from the [releases](../../releases) page.

Inside is a `dsfl` folder that goes on your SD card (the app, three drum kits, the General MIDI
sounds and an empty samples folder) and a `HOW TO INSTALL.txt` with the same steps as below.

## Install

You need a DSi or DSi XL with [TWiLight Menu++](https://github.com/DS-Homebrew/TWiLightMenu) and
about 40 MB free on the SD card. The General MIDI bank is a lot of small files, so it takes more
space than you'd expect. Leave room for your own sounds too.

1. Unzip `DS-FL-v1.1.0.zip`.
2. Copy the `dsfl` folder to the top of your SD card, next to the `_nds` folder.
3. Open TWiLight Menu++ and start `dsfl/DS-FL.nds`.

Stuck on a white screen? See [If it won't start](#if-it-wont-start) below.

Updating is the same thing: copy the new `dsfl` folder over the old one. Your songs, samples and kits
don't get touched.

It also runs on a DS or DS Lite with a flashcart, but you get less room for samples and no Syrum,
since Syrum needs the DSi's extra memory.

## 3DS / 2DS

DS-FL runs on a 3DS or 2DS in DSi mode through nds-bootstrap. You need a 3DS with custom firmware and
TWiLight Menu++ (with nds-bootstrap) already set up on the SD card. If you don't have that yet, follow
the guide at [3ds.hacks.guide](https://3ds.hacks.guide/) and then install TWiLight Menu++ first.

The easy way, with Universal-Updater:

1. In Universal-Updater, open the store list and add the DS-FL store. Scan the left QR code with its QR
   button, or type `https://raw.githubusercontent.com/y2krazybeats/ds-fl/main/ds-fl.unistore`.
2. Open DS-FL and pick "Install everything (first time)". Later, "Update DS-FL only" is all you need.
3. DS-FL shows up on the HOME Menu.

| Universal-Updater store (installs everything) | FBI (the HOME Menu icon only) |
|---|---|
| ![DS-FL store QR](docs/3ds-qr-store.png) | ![DS-FL.cia QR](docs/3ds-qr-fbi.png) |

**With FBI:** Remote Install > Scan QR Code, then scan the right QR code. It always grabs the newest
`DS-FL.cia`. That's just the HOME Menu icon, so do steps 1 and 2 of "By hand" below first, or the icon
has nothing to start.

By hand:

1. Copy the `dsfl` folder from the zip to the root of the SD card, same as on a DSi.
2. Get `bootstrap.cia` from [YANBF](https://github.com/YANBForwarder/YANBF/releases) and the "DS Game
   Forwarder pack" from [NTR_Forwarder](https://github.com/RocketRobz/NTR_Forwarder/releases). Copy the
   contents of the pack's "for SD card root" folder to the root of the SD card.
3. Copy `bootstrap.cia` and `3DS/DS-FL.cia` (from the zip) to the card and install both with FBI.
4. Start DS-FL from the HOME Menu.

The CIA is a forwarder: it starts `dsfl/DS-FL.nds` through nds-bootstrap, so DS-FL can still read and
write your SD card. Keep the `.nds` in `dsfl/`, or the icon won't find it. You can also just start
`dsfl/DS-FL.nds` from TWiLight Menu++ like on a DSi.

## If it won't start

**White screen on a DSi or DSi XL.** This is almost always the way the DSi was hacked, not DS-FL itself.
People who got it fixed did it by installing Unlaunch:

1. Follow [Installing Unlaunch](https://dsi.cfw.guide/installing-unlaunch.html) on dsi.cfw.guide. Back
   up your NAND first, like the guide says. Unlaunch changes the console's internal memory, so don't
   skip that.
2. Copying `unlaunch-installer.dsi` to the SD card isn't enough. You have to open it from TWiLight Menu++
   and pick "Install unlaunch".
3. Start `dsfl/DS-FL.nds` from TWiLight Menu++ again, in DSi mode (highlight it, press Y, "Run in").

**Quick workaround:** highlight DS-FL, press Y and set "Run in" to DS mode. It starts, but you get less
room for samples and no Syrum.

**3DS / 2DS:** update TWiLight Menu++ and nds-bootstrap to the newest versions, and set DS-FL to run in
DSi mode.

**Still stuck?** [Open an issue](../../issues) with your console, how it was hacked (Unlaunch, Memory
Pit, ...), your TWiLight Menu++ version and a photo of the screen.

## Where it runs

| Console or emulator | How well |
|---|---|
| DSi / DSi XL | Everything. TWiLight Menu++ in DSi mode. |
| 3DS / 2DS / New 3DS | Everything, through TWiLight Menu++ or the HOME Menu icon (see above). |
| DS / DS Lite | With a flashcart, in DS mode: less room for samples and no Syrum. |
| melonDS | The best emulator for it. DSi mode needs your own DSi BIOS and NAND dumps; without them it runs in DS mode. |
| DeSmuME | Starts in DS mode, so no Syrum, and it's slower than melonDS. |
| DraStic and Android handhelds (Anbernic etc.) | DS mode at best, and not tested yet. Tell us how it goes in an issue. |

## What you can make beats with

Tap "+ Add" at the bottom of the channel rack to add a channel.

| Instrument | What it does |
|---|---|
| Sampler | Plays any WAV. One-shots, tempo-synced loops, or a slicer that chops a loop across the keys. |
| Mic recording | Record your voice (or anything) with the DS mic, straight into a new sampler channel. |
| DS Synth | Two oscillators, a filter and an envelope. 36 presets (leads, pads, keys, plucks, basses, brass, FX). |
| Wave Draw | Draw one cycle of a waveform with the stylus and play it. You can start from a sine, saw, square, triangle, smooth or random shape. |
| DS Rompler | 47 sampled instruments built into the app: pianos, organs, guitars, basses, strings, winds, mallets and choirs. |
| General MIDI | All 128 General MIDI sounds (from TimGM6mb). Comes in the zip. |
| My SoundFonts | Your own `.sf2` files, sent over from the Wi-Fi page. |
| Syrum | A wavetable synth with its own full-screen editor and 42 presets. |

Every channel gets volume, pan, pitch (up to 24 semitones either way), fine tune and drive. Instrument
channels also get an arpeggiator.

### Syrum

Syrum is the big one. Two wavetable oscillators with up to 7 voices of unison each, 10 wavetables
plus any you draw yourself, a filter with 5 modes, two envelopes, two LFOs, distortion, delay, reverb
and chord pads. The 42 presets cover leads, basses (growls, wobbles, reese, riddim), pads, plucks,
bells, keys, chords and brass, plus an init patch to start from scratch.

To open it, add a Syrum channel. To get back into it later, select the channel and tap the swap
button in the dock (or hold the channel name and pick "Plugin window"), then tap "Open Syrum". That
window also has four macro knobs (cutoff, resonance, wavetable position and reverb) that you can automate.
The editor takes over both screens.

- L and R flip through the pages: OSC A, OSC B, FILTER, MOD, FX and GLOBAL.
- Up and Down change the preset. Left and Right move the keyboard up or down an octave.
- Play it on the touch keyboard, or turn on CHORDS on the GLOBAL page for chord pads.
- SELECT holds notes and B stops them. X swaps the screens so you can touch the top panels.
- START plays your beat while you tweak, and Y takes you back to DS-FL.
- SAVE on the GLOBAL page keeps a sound in one of 8 slots (stored in `dsfl/syrum/presets.bin`).

Each project saves its own Syrum sound, so opening an old beat brings its patch back.

Syrum works the DS harder than anything else in the app, so you get one live Syrum per project. If
you want a second one, render the first to audio and then add another.

## Render to audio

Hold a channel name and pick "Render to audio". DS-FL records that channel's patterns into a WAV and
swaps the instrument for a slicer that plays it back, one slice per pattern. The rendered channel
barely uses any CPU.

Volume, pan and the mixer insert still work after rendering. The sound, notes and effects of the
instrument itself are printed into the WAV. If you change your mind, pick "Unrender" on the same
channel and you get the instrument and its notes back. Rendered files are saved in `dsfl/bounces/`.

## Automation

Go to tweak mode (the swap button at the right of the dock), tap REC and move knobs while the beat
plays. Every knob you touch gets a lane under the playlist. Drag the track names up to scroll down to
the lanes. On a lane you can draw a new shape with the stylus or drag the points around, and Y deletes
the point you picked. With the Del tool, tapping a lane's name deletes the whole lane. A beat can have 8 lanes.

Automation plays in SONG mode and follows the playlist. If you're in PAT mode, REC switches to SONG
mode for you.

## Chop

Hold a sampler channel and pick "Chop sample..." (or tap Chop in the sampler window). Slice the sample
into 4, 8 or 16 even parts, or on the hits. Tap a slice to hear it, drag a line to move it, and use + Add
and - Delete to change them. Lines snap to the nearest zero crossing and each slice gets a tiny fade, so
nothing clicks. Then:

- Slices to piano roll: one channel plays the slices from C5 up, and the notes are laid out so it plays
  the loop back as it was. The chopped file is saved in `dsfl/chops/`.
- Slices to channels: each slice gets its own channel, with a step where it falls in the loop. The
  original channel gets muted.

## Mic recording

\+ Add > Mic recording. Count-in (1 bar) and the metronome are switches at the top, and the meter shows
the level. Tap the big button to record over your beat and tap it again to stop. Then drag the ends to
trim, Normalize if it's quiet, and Save. Takes are 16 kHz mono and go to `dsfl/recordings/`. How long you
can record depends on free memory; the screen tells you.

## Export

L+X, or File > Export. Pick the whole song or the pattern you're on, then:

- Mix: one WAV, plus the share card picture.
- Stems: one WAV per mixer track, in a folder of their own.
- MIDI: every channel as a track, laid out like your playlist. It opens in FL Studio.

Files go to `dsfl/exports/<song name>/`. Nothing gets overwritten (you get `_2`, `_3` and so on), there's a
Cancel button, and DS-FL checks the card has room before it starts. Automation is printed into the audio.

## Everything else

- Channel rack: up to 16 channels, 16 to 64 steps, rolls, a velocity graph, mute and solo, and a swing
  box in the title bar (drag it, 0 to 75%). Hold a channel > Ignore swing keeps that one straight.
- Piano roll: draw, move, resize and select notes. Slide notes for 808 glides. Copy and paste bars.
- Playlist: pattern clips and audio clips, a loop region, play from any bar, and track mute. Tap a
  clip to pick it up and tap anywhere to paste it, cut pieces included.
- Mixer: 8 inserts and a master, with 3-band EQ, tempo-synced delay, reverb and sidechain ducking.
  The master has a soft clipper.
- Settings > Speakers > Loud makes DS-FL louder on the speakers of a 2DS or 3DS (exports aren't affected).
- Pads: 16 drum pads, chord pads with an arpeggiator, and an XY pad for filter and delay throws. You
  can record from the pads with a count-in.
- Projects: as many songs as your card holds, autosave, undo and redo. File > New... starts you on a
  starter beat, an empty project or a 10-step tutorial.
- MIDI import: turn a `.mid` into a project that uses your drum kit and the General MIDI sounds.
- Looks: five themes and a colour editor, spectrum and waveform visualizers, and picture help on
  every screen.

## The Wi-Fi page

This is how you move stuff between the DS and your phone or computer.

1. In DS-FL press L + SELECT, then tap Wi-Fi in the File tab.
2. The DSi connects to the Wi-Fi network saved in its settings and shows an address and a QR code.
   The address is your own DSi's spot on your home network, so it'll be different for everyone.
3. Open that address on a phone or laptop connected to the same Wi-Fi.
   - Download your mix, the stems, the MIDI, the project file, or all of it as one ZIP.
   - Upload `.mid`, `.wav`, `.mp3`, `.m4a`, `.sf2` or `.dsfl` files. MIDI shows up in File > New...,
     WAVs in the browser and SoundFonts under + Add > My SoundFonts.
4. Press Done (or B) when you're finished. Music pauses while the page is open.

## Controls

| Button | What it does |
|---|---|
| START | Play / stop |
| L + START | Save |
| SELECT | Switch between pattern and song mode |
| L + SELECT | Main menu (File, Look, Settings, Help) |
| R + SELECT | Metronome |
| L + B / R + B | Undo / redo |
| L + X | Export: mix, stems or MIDI |
| L + R | Next view |
| X | Next knob on the top screen |
| Left / Right | Turn that knob (hold R for bigger steps) |
| Y + Left / Right | Previous / next pattern |
| Up / Down | Select a channel, scroll the keys or move the cursor, depending on the view |
| A / B | Place / delete, or load / back, depending on the view |
| Y | Hear the selected channel |
| R + START | Change the visualizer |

On the touch screen, the dock along the bottom switches views and "?" opens help for whatever screen
you're on. The swap button turns the touch screen into big knobs for the thing you're editing, or
opens Syrum.

## Drum kits

Three of my Y2KRAZY kits come with it: Vol 1, Vol 2 and Young Money, 16 sounds each. Vol 1 is the
default kit, so it's what you hear in the starter beat and the tutorial.

Open the browser, tap Kits and pick one. "Load kit into rack" puts it on your channels and "Demo
loop" plays a quick beat made from that kit.

The kits are free to use in your own beats. Just don't resell them or reupload them as a kit.

## Using your own sounds

Samples: put WAVs in `dsfl/samples/` or send them from the Wi-Fi page. DS-FL opens 8, 16 and 24-bit
and float WAVs, mono or stereo, up to 48 kHz. If you want to save space, 16-bit mono at 22 to 32 kHz
is plenty, and short sounds load fastest. MP3 and M4A files have to come in through the Wi-Fi page.

Kits: drop a kit folder into `dsfl/kits/`, just as you downloaded it. Subfolders like `Kicks/` and
`Snares/` are fine. "Load kit into rack" picks a kick, clap, hat, snare, perc, 808 and open hat by their
file or folder names and puts them on matching channels.

If you want to choose the sounds and their order yourself, add a `kit.txt` with one line per sound:

```
01 Kick.wav|Kick|0
02 808.wav|808|60
```

That's the file (it can be in a subfolder, like `Kicks/Kick 1.wav`), the channel name and the root key
(0 for drums, 60 for an 808 tuned to C). "Load kit into rack" uses the first 8 lines. Add a `demo.wav` to the folder if you want the "Demo loop" button
to play something.

SoundFonts: drop an `.sf2` on the Wi-Fi page. Your browser converts it, and the DS lists it
under + Add > My SoundFonts.

## What's in this repo

| Folder | What's in it |
|---|---|
| `source/` | DS-FL itself, written in C |
| `source/syrum/` | The Syrum synth engine and its editor |
| `tools/` | Asset generators, the General MIDI bank builder and the release packager |
| `tests/` | Unit tests, plus a simulator that runs the real app on a PC and screenshots every screen |
| `assets/` | The drum kits that go in the zip, and the 3DS banner |
| `docs/` | The install guide from the zip, and the demo GIF |

## Building it yourself

DS-FL builds with [BlocksDS](https://blocksds.skylyrac.net/) v1.25.0. Stick with that version for
now. Newer BlocksDS releases rewrote the Wi-Fi library, and the Wi-Fi page doesn't work with them yet.

```
make
```

That gives you `DS-FL.nds`. With Docker:

```
docker run --rm -v "$PWD":/work -w /work skylyrac/blocksds:slim-v1.25.0 make
```

On Windows, install BlocksDS through the Wonderful Toolchain and run `make` from its shell.

To build the General MIDI bank from the TimGM6mb SoundFont and package the release zip:

```
gcc -O2 -Isource tools/sounds/adpcm_enc.c -o /tmp/adpcm_enc
python3 tools/sounds/gm.py /usr/share/sounds/sf2/TimGM6mb.sf2 library   # needs numpy, scipy and ffmpeg
bash tools/package.sh v1.1.0
```

The tests run on a regular PC. `.github/workflows/build.yml` lists them all. `tests/build_sim.sh` and
`tests/run_sim.sh` run the actual app against fake DS hardware and save a picture of every screen.
`tests/run_scenes.sh` plays through each feature the same way. The 3DS CIA is built in CI with the YANBF
generator.
`DESIGN.md` has the layout rules the screens follow. A new version heading at the top of `CHANGELOG.md` gets built and
published as a release when it lands on `main` (pushing a `v` tag works too).

## Made with AI, and open for you to improve

Yes, I used AI to build this. I came up with DS-FL, decided what every feature does and tested every
build on my own DSi. Claude wrote the code from my direction. Without it I wouldn't have been able
to make a DAW for a 2009 handheld, and now I can make beats wherever I am.

That also means it's far from perfect, and I'd love for people to take it further. Fork it, fix
what bugs you, add the instrument you wish it had, port it to something else, make it yours. If you
build something cool on top of it, open a pull request or just send it to me. `CONTRIBUTING.md` has
the basics.

## License

DS-FL is free software under GPL-3.0 (see `LICENSE`). Other people's code and assets used in it are
credited in `THIRD_PARTY_NOTICES.md`.

Made by y2krazy. Inspired by FL Studio, not affiliated with or endorsed by Image-Line.
