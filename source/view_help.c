#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "skin.h"
#include "ui.h"

#define BTN_Y 152
#define LEG_Y 107
static const char *k_title[HELP_PAGES] = { "Buttons", "Channel rack", "Piano roll", "Playlist", "Pads", "Mixer", "Sounds + browser",
    "Share your beat", "Automation", "Chop", "Mic recording", "Export", "About" };

int help_page_for_view(int view)
{
    switch (view) {
    case VIEW_RACK: return HP_RACK;
    case VIEW_PIANO: return HP_PIANO;
    case VIEW_PLAYLIST: return HP_PLAYLIST;
    case VIEW_PADS: return HP_PADS;
    case VIEW_MIXER: return HP_MIXER;
    case VIEW_BROWSER: return HP_SOUNDS;
    default: return HP_BUTTONS;
    }
}

static void dot(Surf *s, int n, int x, int y)
{
    char t[12];
    snprintf(t, sizeof(t), "%d", n);
    gfx_disc(s, x, y, 5, C_ACCENT);
    gfx_text_c(s, F_SMALL, x - 5, 10, y - 5, t, C_TEXT_DARK);
}

static void legend(Surf *s, const char *const *lines, int n)
{
    for (int i = 0; i < n; i++) {
        int y = LEG_Y + i * 11;
        dot(s, i + 1, 9, y + 5);
        gfx_text_fit(s, F_SMALL, 18, y, 234, lines[i], C_TEXT);
    }
}

static void frame(Surf *s, int x, int y, int w, int h)
{
    gfx_round(s, x - 1, y - 1, w + 2, h + 2, C_BORDER);
    gfx_fill(s, x, y, w, h, HEXC(0x2E363B));
    gfx_fill(s, x, y, w, 8, C_TITLE_BOT);
}

static void key_cap(Surf *s, int cx, int cy, const char *t, int lit)
{
    gfx_disc(s, cx, cy, 6, lit ? C_ACCENT : HEXC(0x5A666E));
    gfx_text_c(s, F_SMALL, cx - 6, 12, cy - 5, t, lit ? C_TEXT_DARK : C_TEXT);
}

static void pg_buttons(App *a, Surf *s)
{
    int L = a->helpMods & 1, R = a->helpMods & 2;
    gfx_round(s, 54, 26, 108, 76, HEXC(0x4A555D));
    gfx_round(s, 56, 28, 104, 72, HEXC(0x3B454C));
    gfx_round(s, 82, 34, 52, 40, C_BORDER);
    gfx_fill(s, 84, 36, 48, 36, HEXC(0x56707C));
    gfx_text_c(s, F_SMALL, 84, 48, 49, "touch", C_TEXT);
    gfx_round(s, 52, 20, 24, 8, L ? C_ACCENT : HEXC(0x5A666E));
    gfx_text_c(s, F_SMALL, 52, 24, 18, "L", L ? C_TEXT_DARK : C_TEXT);
    gfx_round(s, 140, 20, 24, 8, R ? C_ACCENT : HEXC(0x5A666E));
    gfx_text_c(s, F_SMALL, 140, 24, 18, "R", R ? C_TEXT_DARK : C_TEXT);
    gfx_fill(s, 61, 55, 16, 6, HEXC(0x5A666E));
    gfx_fill(s, 66, 50, 6, 16, HEXC(0x5A666E));
    key_cap(s, 147, 44, "X", 0);
    key_cap(s, 138, 55, "Y", 0);
    key_cap(s, 156, 55, "A", 0);
    key_cap(s, 147, 66, "B", 0);
    gfx_round(s, 118, 84, 12, 5, HEXC(0x5A666E));
    gfx_round(s, 144, 84, 12, 5, HEXC(0x5A666E));
    gfx_text_c(s, F_SMALL, 112, 24, 90, "SEL", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 138, 24, 90, "STA", C_TEXT_DIM);

    if (!L && !R) {
        static const char *lt[] = { "D-pad:", "move,", "turn knobs", "", "Hold L / R:", "combos" };
        for (int i = 0; i < 6; i++) gfx_text(s, F_SMALL, 4, 34 + i * 10, lt[i], i < 3 ? C_TEXT : C_ACCENT);
        static const char *rt[] = { "X  next knob", "Y + < >  pattern", "A  place / load", "B  delete / back", "START  play",
            "SELECT  pat / song" };
        for (int i = 0; i < 6; i++) gfx_text_fit(s, F_SMALL, 168, 30 + i * 11, 88, rt[i], C_TEXT);
    } else {
        static const char *lc[] = { "L+START  save", "L+SELECT menu", "L+X  export", "L+B  undo", "L+R  next screen",
            "L+tap  delete / solo" };
        static const char *rc[] = { "R+B  redo", "R+SELECT  metronome", "R+START  visualizer", "R+tap step: roll", "R+tap note: slide",
            "R+drag ruler: loop" };
        const char *const *c = L ? lc : rc;
        gfx_fill(s, 0, 104, GW, 46, C_WIN);
        for (int i = 0; i < 6; i++) gfx_text_fit(s, F_SMALL, 8 + (i / 3) * 124, 108 + (i % 3) * 13, 120, c[i], C_ACCENT);
        return;
    }
    gfx_text_c(s, F_SMALL, 0, GW, 110, "Tap the fruit (top-left of a window) for this menu.", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 0, GW, 122, "The ? in the dock opens help for the screen you're on.", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 0, GW, 134, "L+R switches screens.  Dock: the 6 screens.", C_TEXT_DIM);
}

static void pg_rack(Surf *s)
{
    frame(s, 40, 20, 176, 82);
    static const char *nm[4] = { "Kick", "Clap", "Hat", "808" };
    static const char *pat[4] = { "x...x...", "..x...x.", "xxxxxxxx", "x.....x." };
    for (int r = 0; r < 4; r++) {
        int y = 32 + r * 15;
        gfx_disc(s, 48, y + 5, 3, r == 2 ? HEXC(0x7D868C) : C_GREEN);
        gfx_ring(s, 58, y + 5, 4, C_TEXT_DIM);
        gfx_round(s, 66, y, 40, 11, r == 0 ? C_BTN_SEL_TOP : C_BTN_TOP);
        gfx_text_fit(s, F_SMALL, 69, y, 36, nm[r], C_TEXT);
        for (int k = 0; k < 8; k++)
            gfx_fill(s, 110 + k * 12, y + 1, 10, 9, pat[r][k] == 'x' ? C_STEP_ON : ((k / 4) & 1 ? C_STEP_B : C_STEP_A));
    }
    gfx_round(s, 66, 92, 40, 8, C_BTN_TOP);
    gfx_text_c(s, F_SMALL, 66, 40, 89, "+ Add", C_TEXT);
    dot(s, 1, 210, 36);
    dot(s, 2, 86, 22);
    dot(s, 3, 40, 52);
    dot(s, 4, 112, 96);
    static const char *l[4] = { "Tap / drag steps.  Hold a step: roll, velocity, pitch",
        "Tap a channel: select.  Again: piano roll.  Hold: menu", "Light = mute (L+tap: solo)",
        "+ Add (or tap the free space): pick an instrument" };
    legend(s, l, 4);
}

static void pg_piano(Surf *s)
{
    frame(s, 34, 20, 188, 82);
    static const char *tl[4] = { "Draw", "Slide", "Sel", "Del" };
    for (int i = 0; i < 4; i++) {
        gfx_round(s, 118 + i * 25, 21, 23, 7, i == 2 ? C_ACCENT_DIM : C_BTN_BOT);
        gfx_text_c(s, F_SMALL, 118 + i * 25, 23, 18, tl[i], C_TEXT);
    }
    for (int k = 0; k < 9; k++) gfx_fill(s, 35, 30 + k * 8, 14, 7, (k % 3 == 1) ? KEYC(C_KEY_BLACK) : KEYC(C_KEY_WHITE));
    for (int x = 52; x < 220; x += 21) gfx_vline(s, x, 30, 70, C_PR_BEAT);
    static const int n[6][3] = { { 52, 46, 40 }, { 94, 38, 20 }, { 115, 54, 20 }, { 136, 46, 20 }, { 178, 62, 30 }, { 160, 78, 18 } };
    for (int i = 0; i < 6; i++) gfx_round(s, n[i][0], n[i][1], n[i][2], 6, (i >= 1 && i <= 3) ? C_NOTE_SEL : C_NOTE);
    gfx_round_rect(s, 90, 34, 70, 30, C_TEXT);
    dot(s, 1, 200, 52);
    dot(s, 2, 110, 24);
    dot(s, 3, 90, 30);
    dot(s, 4, 28, 60);
    static const char *l[4] = { "Tap the grid: note.  Drag it: move.  Drag its end: length",
        "Short note? Grab just past its end.  L+tap / Del: erase", "Sel: box notes, then drag them all.  B deletes them",
        "Keys: tap to hear, drag to scroll (R+Up/Down: octave)" };
    legend(s, l, 4);
}

static void pg_playlist(Surf *s)
{
    frame(s, 34, 20, 188, 82);
    for (int b = 0; b < 8; b++) {
        char t[3];
        snprintf(t, 3, "%d", b + 1);
        gfx_text(s, F_SMALL, 58 + b * 20, 28, t, C_TEXT_DIM);
    }
    gfx_fill(s, 76, 30, 2, 70, C_ACCENT);
    static const Col cc[3] = { HEXC(0x7FB7D6), HEXC(0xB07AD6), HEXC(0x7DD34F) };
    for (int t = 0; t < 4; t++) {
        int y = 40 + t * 15;
        gfx_disc(s, 42, y + 5, 3, t == 3 ? HEXC(0x7D868C) : C_GREEN);
        if (t < 3) gfx_round(s, 56 + t * 20, y, 80 - t * 10, 11, cc[t]);
    }
    gfx_round(s, 156, 85, 40, 11, cc[2]);
    gfx_fill(s, 194, 85, 3, 11, C_TEXT);
    dot(s, 1, 120, 46);
    dot(s, 2, 204, 90);
    dot(s, 3, 90, 26);
    dot(s, 4, 34, 86);
    static const char *l[4] = { "Draw: tap to place the pattern (brush in the title bar)",
        "Drag a clip's right edge to resize.  Cut splits a clip", "Ruler: play from here.  R+drag: loop.  L+tap: loop off",
        "Track light = mute a track.  Any change: L+B undo" };
    legend(s, l, 4);
}

static void pg_pads(Surf *s)
{
    frame(s, 40, 20, 176, 82);
    static const char *tb[3] = { "Drums", "Chords", "XY" };
    for (int i = 0; i < 3; i++) {
        gfx_round(s, 44 + i * 36, 21, 34, 7, i == 0 ? C_ACCENT_DIM : C_BTN_BOT);
        gfx_text_c(s, F_SMALL, 44 + i * 36, 34, 18, tb[i], C_TEXT);
    }
    gfx_round(s, 176, 21, 36, 7, C_REC);
    gfx_text_c(s, F_SMALL, 176, 36, 18, "REC", C_TEXT);
    for (int i = 0; i < 8; i++) {
        int x = 48 + (i % 4) * 41, y = 34 + (i / 4) * 32;
        gfx_round(s, x, y, 37, 28, i == 5 ? C_ACCENT : HEXC(0x56626A));
        gfx_grad(s, x + 2, y + 2, 33, 8, HEXC(0x6E7A82), HEXC(0x56626A));
    }
    dot(s, 1, 86, 48);
    dot(s, 2, 194, 35);
    dot(s, 3, 98, 35);
    dot(s, 4, 132, 35);
    static const char *l[4] = { "Hit the pads (near the top = louder).  Buttons play 1-8",
        "REC (tap again: REPL).  START counts in, then records", "Chords: 8 chords in your key and mode",
        "XY: filter + space on the whole mix.  LATCH keeps it" };
    legend(s, l, 4);
}

static void pg_mixer(Surf *s)
{
    frame(s, 40, 20, 176, 82);
    for (int i = 0; i < 6; i++) {
        int x = 48 + i * 27;
        gfx_round(s, x, 30, 23, 68, i == 0 ? HEXC(0x4A5860) : HEXC(0x3B454C));
        static const char *e = "EDR";
        for (int k = 0; k < 3; k++) {
            char t[2] = { e[k], 0 };
            gfx_text(s, F_SMALL, x + 2 + k * 7, 31, t, (i + k) % 3 == 0 ? C_ACCENT : C_TEXT_DIM);
        }
        gfx_fill(s, x + 10, 46, 3, 44, C_BORDER);
        gfx_round(s, x + 5, 56 + (i * 7) % 24, 13, 6, C_BTN_SEL_TOP);
        gfx_fill(s, x + 18, 70 - i * 2, 2, 26 + i * 2, C_GREEN);
    }
    dot(s, 1, 66, 76);
    dot(s, 2, 62, 23);
    dot(s, 3, 44, 92);
    dot(s, 4, 200, 60);
    static const char *l[4] = { "Drag faders and pan.  Light = mute", "E D R = EQ, delay, reverb: tap one to tweak it",
        "SIDECHAIN (top): DUCK = channel, AMT, REL", "Route: tap a channel's mixer # in the rack" };
    legend(s, l, 4);
}

static void pg_sounds(Surf *s)
{
    frame(s, 40, 20, 176, 82);
    gfx_round(s, 150, 21, 30, 7, C_BTN_SEL_BOT);
    gfx_text_c(s, F_SMALL, 150, 30, 18, "Kits", C_TEXT);
    static const char *f[5] = { "01 Glo", "02 Plugg", "03 Trap", "01 Kick.wav", "02 808.wav" };
    for (int i = 0; i < 5; i++) {
        int y = 32 + i * 11;
        if (i == 3) gfx_fill(s, 41, y, 174, 11, HEXC(0x4A5860));
        gfx_round(s, 46, y + 3, 8, 5, i < 3 ? HEXC(0xC9A65A) : HEXC(0x7FB7D6));
        gfx_text(s, F_SMALL, 58, y, f[i], i < 3 ? HEXC(0xE6D3A3) : C_TEXT);
    }
    gfx_round(s, 44, 90, 50, 9, C_BTN_BOT);
    gfx_text_c(s, F_SMALL, 44, 50, 88, "Demo loop", C_TEXT);
    gfx_round(s, 98, 90, 114, 9, C_BTN_SEL_BOT);
    gfx_text_c(s, F_SMALL, 98, 114, 88, "Load kit into rack", C_TEXT);
    dot(s, 1, 200, 70);
    dot(s, 2, 186, 24);
    dot(s, 3, 216, 94);
    dot(s, 4, 30, 30);
    static const char *l[4] = { "Tap a sound: hear it.  Tap again (or A): load it", "Kits: your kits, Demo loop, Load kit into rack",
        "+ Add: General MIDI, My SoundFonts, DS Synth", "Every channel: PITCH, FINE (cents), DRIVE" };
    legend(s, l, 4);
}

static void box(Surf *s, int x, int y, const char *t1, const char *t2, Col c)
{
    gfx_round(s, x, y, 54, 36, c);
    gfx_round(s, x + 2, y + 2, 50, 32, HEXC(0x2E363B));
    gfx_text_c(s, F_SMALL, x, 54, y + 6, t1, C_TEXT);
    gfx_text_c(s, F_SMALL, x, 54, y + 18, t2, C_TEXT_DIM);
}

static void pg_share(Surf *s)
{
    box(s, 4, 36, "L+X", "Mix", C_ACCENT);
    box(s, 68, 36, "WAV +", "card .png", C_GREEN);
    box(s, 132, 36, "Wi-Fi", "page", HEXC(0x7FB7D6));
    box(s, 196, 36, "post it", "IG / TG", HEXC(0xB07AD6));
    for (int i = 0; i < 3; i++) gfx_tri(s, 59 + i * 64, 50, 6, 8, 0, C_TEXT);
    gfx_text_c(s, F_SMALL, 0, GW, 22, "Make a beat, then share it in 4 steps", C_ACCENT);
    gfx_text_c(s, F_SMALL, 0, GW, 80, "SONG mode exports the arrangement, PAT a seamless loop", C_TEXT_DIM);
    static const char *l[4] = { "L+X, then Mix: the song or the pattern you're on", "The WAV and a share card land in dsfl/exports",
        "File > Wi-Fi: open the address on your laptop", "Post the card with the WAV, tag your page" };
    legend(s, l, 4);
}

static void lane_curve(Surf *s, int x0, int y0, int w, int h, int pts)
{
    static const int v[6] = { 80, 20, 60, 90, 30, 50 };
    int px = -1, py = 0;
    for (int i = 0; i < 6; i++) {
        int x = x0 + i * (w - 1) / 5, y = y0 + h - 2 - v[i] * (h - 4) / 100;
        if (px >= 0) gfx_line(s, px, py, x, y, HEXC(0xF2A65A));
        if (pts) gfx_fill(s, x - 1, y - 1, 3, 3, i == 3 ? HEXC(0xFFFFFF) : HEXC(0xFFE0B8));
        px = x;
        py = y;
    }
}

static void pg_auto(Surf *s)
{
    frame(s, 34, 20, 188, 82);
    static const Col cc[2] = { HEXC(0x7FB7D6), HEXC(0xB07AD6) };
    for (int t = 0; t < 2; t++) {
        int y = 32 + t * 14;
        gfx_disc(s, 42, y + 5, 3, C_GREEN);
        gfx_round(s, 56 + t * 20, y, 90, 11, cc[t]);
    }
    gfx_fill(s, 35, 62, 30, 38, HEXC(0x5A4A36));
    gfx_text(s, F_SMALL, 37, 62, "Kick", C_TEXT);
    gfx_text(s, F_SMALL, 37, 74, "VOL", HEXC(0xF2A65A));
    gfx_fill(s, 66, 62, 155, 38, HEXC(0x2B3338));
    lane_curve(s, 70, 63, 146, 36, 1);
    gfx_round(s, 186, 30, 30, 9, C_REC);
    gfx_text_c(s, F_SMALL, 186, 30, 28, "REC", C_TEXT);
    dot(s, 1, 180, 34);
    dot(s, 2, 30, 70);
    dot(s, 3, 128, 70);
    dot(s, 4, 160, 92);
    static const char *l[4] = { "Tweak (dock, right): tap REC, move a knob as it plays",
        "Each knob you move gets a lane under the playlist", "Draw on a lane, or drag a point.  Y deletes the point",
        "8 lanes a beat.  Del tool + tap a lane name: delete it" };
    legend(s, l, 4);
}

static void pg_chop(Surf *s)
{
    frame(s, 34, 20, 188, 82);
    static const char *m[4] = { "4", "8", "16", "Hits" };
    for (int i = 0; i < 4; i++) {
        gfx_round(s, 38 + i * 24, 21, 22, 7, C_BTN_BOT);
        gfx_text_c(s, F_SMALL, 38 + i * 24, 22, 18, m[i], C_TEXT);
    }
    for (int x = 38; x < 218; x++) {
        int a = ((x * 37) % 13) + 2;
        if ((x - 38) % 45 < 6) a += 8;
        gfx_vline(s, x, 58 - a, 2 * a, HEXC(0xE6B36A));
    }
    for (int i = 1; i < 4; i++) gfx_vline(s, 38 + i * 45, 32, 52, i == 2 ? C_TEXT : C_ACCENT);
    gfx_round(s, 38, 88, 86, 10, C_BTN_SEL_BOT);
    gfx_text_c(s, F_SMALL, 38, 86, 86, "To piano roll", C_TEXT);
    gfx_round(s, 130, 88, 86, 10, C_BTN_SEL_BOT);
    gfx_text_c(s, F_SMALL, 130, 86, 86, "To channels", C_TEXT);
    dot(s, 1, 140, 24);
    dot(s, 2, 226, 50);
    dot(s, 3, 28, 92);
    dot(s, 4, 226, 92);
    static const char *l[4] = { "Slice it: 4, 8 or 16 even parts, or on the hits", "Tap a slice to hear it.  Drag a line, + Add, - Delete",
        "Piano roll: one channel, slices on C5 and up", "Channels: one channel per slice, steps placed" };
    legend(s, l, 4);
}

static void pg_rec(Surf *s)
{
    frame(s, 34, 20, 188, 82);
    gfx_round(s, 38, 21, 40, 7, C_ACCENT_DIM);
    gfx_text_c(s, F_SMALL, 38, 40, 18, "Count-in", C_TEXT);
    gfx_round(s, 82, 21, 46, 7, C_ACCENT_DIM);
    gfx_text_c(s, F_SMALL, 82, 46, 18, "Metronome", C_TEXT);
    gfx_fill(s, 50, 33, 150, 6, HEXC(0x161B1D));
    gfx_fill(s, 51, 34, 90, 4, C_GREEN);
    gfx_disc(s, 128, 66, 18, C_BORDER);
    gfx_disc(s, 128, 66, 16, HEXC(0x4A555D));
    gfx_disc(s, 128, 66, 8, C_REC);
    gfx_text_c(s, F_SMALL, 34, 188, 87, "Room for about 90 s", C_TEXT_DIM);
    dot(s, 1, 30, 24);
    dot(s, 2, 206, 36);
    dot(s, 3, 152, 60);
    dot(s, 4, 214, 90);
    static const char *l[4] = { "Count-in and metronome are on / off switches", "The meter shows the mic level: aim for the yellow",
        "Tap to record over the beat, tap again to stop", "Trim the ends, Normalize, Save: a new channel" };
    legend(s, l, 4);
}

static void pg_export(Surf *s)
{
    frame(s, 40, 20, 176, 82);
    gfx_round(s, 46, 21, 56, 7, C_ACCENT_DIM);
    gfx_text_c(s, F_SMALL, 46, 56, 18, "Whole song", C_TEXT);
    gfx_round(s, 106, 21, 62, 7, C_BTN_BOT);
    gfx_text_c(s, F_SMALL, 106, 62, 18, "This pattern", C_TEXT);
    static const char *o[3] = { "Mix", "Stems", "MIDI" };
    for (int i = 0; i < 3; i++) {
        gfx_round(s, 50, 32 + i * 22, 156, 18, C_BTN_BOT);
        gfx_text(s, F_SMALL, 60, 35 + i * 22, o[i], C_TEXT);
    }
    dot(s, 1, 178, 24);
    dot(s, 2, 210, 41);
    dot(s, 3, 210, 63);
    dot(s, 4, 210, 85);
    static const char *l[4] = { "L+X (or File > Export): song or this pattern", "Mix: one WAV.  Your share card comes with it",
        "Stems: a WAV for each mixer track", "MIDI: open it in FL Studio.  Saved in dsfl/exports" };
    legend(s, l, 4);
}

static void about_title(App *a, Surf *s)
{
    int shine = (int)((a->frameNo * 3) % 360) - 60;
    gfx_text_big(s, F_TITLE, 10, 20, "DS-FL", 2, HEXC(0xFFD46A), HEXC(0xF07A1A), HEXC(0x101416), shine);
    gfx_text(s, F_SMALL, 10, 56, "by y2krazy", C_TEXT);
}

static void pg_about(App *a, Surf *s)
{
    about_title(a, s);
    gfx_text_fit(s, F_SMALL, 8, 72, 244, "Inspired by FL Studio. Not affiliated with or", C_TEXT);
    gfx_text_fit(s, F_SMALL, 8, 83, 244, "endorsed by Image-Line.", C_TEXT);
    gfx_text_fit(s, F_SMALL, 8, 99, 244, "File > New...: the tutorial, or import a MIDI file", C_ACCENT);
    gfx_text_fit(s, F_SMALL, 8, 111, 244, "Themes: menu > Look", C_ACCENT);
    gfx_text_fit(s, F_SMALL, 8, 125, 244, "Free software, GPL-3.0. Version 1.1.0", C_TEXT);
}

static const char *const k_more[HELP_PAGES][10] = {
    [HP_BUTTONS] = { "START play / stop.  SELECT: PAT <-> SONG mode", "L+START save.  L+SELECT menu.  L+X export",
            "L+B undo, R+B redo: every kind of edit", "L+R next screen.  The dock: tap a screen",
            "X: next knob.  Left / Right turns it (hold R: faster)", "Y+Left / Right: previous / next pattern",
            "R+SELECT metronome.  R+START visualizer", "Dock, right: knobs on the touch screen (tweak)",
            "? in the dock: help for the screen you're on" },
    [HP_RACK] = { "R+tap a step: roll (2, 3, 4 hits in one step)", "Hold L: velocity bars, drag them.  L+tap light: solo",
            "Drag along a row: paint steps.  Swipe up/down: scroll", "Y: hear the channel.  L+Y: clear it in this pattern",
            "Title: pattern, - + steps, SWING knob (drag), lock", "Hold a channel: plugin, render, chop, swing on / off,",
            "   clear, delete.  Orange knob: volume (drag)", "Mixer # box: tap it, then the D-pad picks the insert",
            "Up / Down: select a channel" },
    [HP_PIANO] = { "A: next tool (Draw, Slide, Sel, Del)", "Slide or R+tap: the note glides into the next one",
            "Sel: box notes.  D-pad moves them, B deletes them", "L+Y copy the picked notes, R+Y paste (or the buttons)",
            "Up / Down: scroll the keys (hold R: an octave)", "X picks VEL, LENGTH or SNAP: they shape new notes",
            "Long patterns: 1/2 box = page; tap the ruler to flip", "Top screen: the whole pattern; the orange box is",
            "   the page on screen.  Y: hear the channel" },
    [HP_PLAYLIST] = { "Brush (title bar): the pattern you draw; < > picks", "+Wav: place audio clips (rendered channels)",
            "Del tool or L+drag: erase.  Cut: split a clip", "Track light: mute.  L+tap it: hear only that track",
            "D-pad: the cursor.  L+A: duplicate the clip there", "SELECT: SONG mode plays this; PAT loops a pattern",
            "Tap the ruler: play from there", "R+drag the ruler: loop.  L+tap: loop off", "Automation lanes sit under the tracks: drag the",
            "   track names up / down to scroll to them" },
    [HP_PADS] = { "Drums: 8 pads = your first 8 channels", "Tap high on a pad = loud, low = soft",
            "Buttons play pads 1-8 (< ^ > v  Y X A B)", "RPT: hold a pad to repeat it (1/8 .. 1/32, triplets)",
            "REC, START: counts in, then records your hits;", "   tap REC again for REPL (replaces each pass)",
            "Chords: KEY, mode, 7ths, octave; ARP plays them up,", "   down or random at a rate and gate",
            "XY: drag for filter + space on the whole mix" },
    [HP_MIXER] = { "M = master: soft clipper, reverb and delay", "   (their knobs are on the top screen)",
            "Tap a strip: EQ, pan, sends, sidechain on top", "DELAY / VERB: how much goes to the master effects",
            "SIDECHAIN: DUCK = the channel that pushes it down", "   (the kick), AMT how deep, REL how fast it's back",
            "E D R light up when used: tap one to tweak it", "Faders: drag.  Light: mute, L+tap: solo",
            "Route channels: the mixer # box in the rack" },
    [HP_SOUNDS] = { "+ Add: Sampler, General MIDI, Syrum,", "   My SoundFonts (via Wi-Fi), DS Synth, Wave Draw",
            "Syrum: wavetable synth. Y goes back to DS-FL", "Preset name: tap for the list.  < > steps through",
            "Kits: Demo loop plays the kit in a beat first;", "   Load kit into rack swaps in its 8 sounds",
            "Samples: your WAVs (dsfl/samples or Wi-Fi)", "Sampler: CHOP slices loops, TEMPO SYNC fits the BPM",
            "Wave Draw: draw a cycle with the stylus or pick one", "PITCH +-24, FINE +-50 cents, DRIVE on every channel" },
    [HP_SHARE] = { "File > Wi-Fi, then the address (or the QR) on your", "   laptop or phone, same Wi-Fi as the DS",
            "The page: full mix, MIDI, stems, everything (ZIP)", "To DS: drop .mid .wav .sf2 on the page",
            "MIDI arrives in File > New...: import = a new song", "SoundFonts land in + Add > My SoundFonts",
            "GB switch on the page: the Game Boy look", "Keep the Wi-Fi screen open while files move;",
            "   B goes back (touch can lag while Wi-Fi works)" },
};

static int has_more(int pg) { return k_more[pg][0] != NULL; }

static void pg_more(Surf *s, int pg)
{
    gfx_text(s, F_SMALL, 8, 18, "MORE", C_ACCENT);
    for (int i = 0; i < 10 && k_more[pg][i]; i++) {
        const char *t = k_more[pg][i];
        int cont = t[0] == ' ';
        if (!cont) gfx_fill(s, 8, 35 + i * 12, 3, 3, C_ACCENT);
        gfx_text_fit(s, F_SMALL, cont ? 24 : 16, 30 + i * 12, cont ? 228 : 236, cont ? t + 3 : t, C_TEXT);
    }
}

void help_draw(App *a, Surf *s)
{
    int pg = a->helpPage % HELP_PAGES;
    if (a->helpMore && has_more(pg)) pg_more(s, pg);
    else switch (pg) {
        case HP_BUTTONS: pg_buttons(a, s); break;
        case HP_RACK: pg_rack(s); break;
        case HP_PIANO: pg_piano(s); break;
        case HP_PLAYLIST: pg_playlist(s); break;
        case HP_PADS: pg_pads(s); break;
        case HP_MIXER: pg_mixer(s); break;
        case HP_SOUNDS: pg_sounds(s); break;
        case HP_SHARE: pg_share(s); break;
        case HP_AUTO: pg_auto(s); break;
        case HP_CHOP: pg_chop(s); break;
        case HP_REC: pg_rec(s); break;
        case HP_EXPORT: pg_export(s); break;
        default: pg_about(a, s); break;
        }
    ui_button(s, 4, BTN_Y + 2, 26, 16, NULL, 0);
    gfx_tri(s, 14, BTN_Y + 6, 5, 8, 1, C_TEXT);
    ui_button(s, 226, BTN_Y + 2, 26, 16, NULL, 0);
    gfx_tri(s, 237, BTN_Y + 6, 5, 8, 0, C_TEXT);
    int more = has_more(pg), tw0 = more ? 140 : 192;
    gfx_text_c(s, F_SMALL, 32, tw0, BTN_Y + 1, k_title[pg], C_ACCENT);
    int dx = 32 + tw0 / 2 - HELP_PAGES * 4;
    for (int i = 0; i < HELP_PAGES; i++) gfx_disc(s, dx + i * 8 + 4, BTN_Y + 15, 2, i == pg ? C_ACCENT : HEXC(0x56626A));
    if (more) ui_button(s, 174, BTN_Y + 2, 50, 16, a->helpMore ? "Picture" : "More (A)", a->helpMore);
}

int help_tick(App *a, Surf *s)
{
    if (a->helpPage == HP_ABOUT && (a->frameNo & 1) == 0) {
        gfx_fill(s, 0, 18, GW, 50, C_WIN);
        about_title(a, s);
        ui_rows(s, 18, 68);
        return 1;
    }
    return 0;
}

void help_touch(App *a, int x, int y)
{
    if (y < BTN_Y) return;
    if (x < 40) {
        a->helpPage = (a->helpPage + HELP_PAGES - 1) % HELP_PAGES;
        a->helpMore = 0;
    } else if (x >= 226) {
        a->helpPage = (a->helpPage + 1) % HELP_PAGES;
        a->helpMore = 0;
    } else if (x >= 172 && has_more(a->helpPage % HELP_PAGES)) a->helpMore ^= 1;
    a->dirtyBot = 1;
}

void help_keys(App *a, Input *in)
{
    int mods = ((in->held & KEY_L) ? 1 : 0) | ((in->held & KEY_R) ? 2 : 0);
    if (mods != a->helpMods) {
        a->helpMods = mods;
        if (a->helpPage == HP_BUTTONS) a->dirtyBot = 1;
    }
    if (mods) return;
    if (in->rep & KEY_LEFT) {
        a->helpPage = (a->helpPage + HELP_PAGES - 1) % HELP_PAGES;
        a->helpMore = 0;
        a->dirtyBot = 1;
    }
    if (in->rep & KEY_RIGHT) {
        a->helpPage = (a->helpPage + 1) % HELP_PAGES;
        a->helpMore = 0;
        a->dirtyBot = 1;
    }
    if ((in->down & (KEY_A | KEY_UP | KEY_DOWN)) && has_more(a->helpPage % HELP_PAGES)) {
        a->helpMore ^= 1;
        a->dirtyBot = 1;
    }
}
