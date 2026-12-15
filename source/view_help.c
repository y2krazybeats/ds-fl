#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "version.h"
#include "views.h"
#include "skin.h"
#include "ui.h"

#define BTN_Y 152
#define LEG_Y 103
static const char *k_title[HELP_PAGES] = { "Buttons", "Channel rack", "Piano roll", "Playlist", "Pads", "Mixer", "Sounds", "Sharing",
    "Automation", "Chop", "Export", "About" };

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

#ifdef DSFL_SIM
extern void sim_obj_add(const Surf *s, int x, int y, int w, int h, const char *what);
#endif

/* A small labelled box in the help pictures. Tall enough for the text. */
static void tab(Surf *s, int x, int y, int w, const char *t, Col bg, Col fg)
{
#ifdef DSFL_SIM
    sim_obj_add(s, x, y, w, 12, "(button)");
#endif
    gfx_round(s, x, y, w, 12, bg);
    gfx_text_c(s, F_SMALL, x, w, y, t, fg);
}

static void dot(Surf *s, int n, int x, int y)
{
#ifdef DSFL_SIM
    sim_obj_add(s, x - 5, y - 5, 11, 11, "(badge)");
#endif
    char t[12];
    snprintf(t, sizeof(t), "%d", n);
    gfx_disc(s, x, y, 5, C_ACCENT);
    gfx_text_c(s, F_SMALL, x - 5, 10, y - 5, t, C_TEXT_DARK);
}

static void legend(Surf *s, const char *const *lines, int n)
{
    for (int i = 0, num = 0; i < n; i++) {
        int y = LEG_Y + i * 12, cont = lines[i][0] == ' ';
        if (!cont) dot(s, ++num, 9, y + 5);
        gfx_text_fit(s, F_SMALL, 18, y, 234, cont ? lines[i] + 3 : lines[i], cont ? C_TEXT_DIM : C_TEXT);
    }
}

static void frame_bar(Surf *s, int x, int y, int w, int h, int bar)
{
    gfx_round(s, x - 1, y - 1, w + 2, h + 2, C_BORDER);
    gfx_fill(s, x, y, w, h, HEXC(0x2E363B));
    gfx_fill(s, x, y, w, bar, C_TITLE_BOT);
}
static void frame(Surf *s, int x, int y, int w, int h) { frame_bar(s, x, y, w, h, 8); }
/* A picture whose title bar holds tabs (12 px tall). */
static void frame_tabs(Surf *s, int x, int y, int w, int h) { frame_bar(s, x, y, w, h, 14); }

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
        static const char *lt[] = { "D-pad:", "move and", "turn knobs", "", "", "" };
        for (int i = 0; i < 6; i++) gfx_text(s, F_SMALL, 4, 34 + i * 10, lt[i], i < 3 ? C_TEXT : C_ACCENT);
        static const char *rt[] = { "X  next knob", "Y + < >  pattern", "A  place / load", "B  delete / back", "START  play",
            "SELECT  pat / song" };
        for (int i = 0; i < 6; i++) gfx_text_fit(s, F_SMALL, 168, 30 + i * 11, 88, rt[i], C_TEXT);
    } else {
        static const char *lc[] = { "L+START  save", "L+SELECT  menu", "L+X  export", "L+B  undo", "L+R  next screen",
            "L+tap  delete / solo", "L+Y  copy notes", NULL };
        static const char *rc[] = { "R+B  redo", "R+SELECT  metronome", "R+START  visualizer", "R+START in Syrum: REC", "R+tap step  roll",
            "R+tap note  slide", "R+drag ruler  loop", "R+Y  paste notes" };
        const char *const *c = L ? lc : rc;
        gfx_fill(s, 0, 104, GW, 46, C_WIN);
        for (int i = 0; i < 8 && c[i]; i++) gfx_text_fit(s, F_SMALL, 8 + (i / 4) * 124, 105 + (i % 4) * 11, 120, c[i], C_TEXT);
        return;
    }
    gfx_text_c(s, F_SMALL, 0, GW, 110, "Hold L or R to see what they do with other buttons.", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 0, GW, 122, "The ? in the dock opens help for the screen you're on.", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 0, GW, 134, "The fruit at the top left opens this menu.", C_TEXT_DIM);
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
    tab(s, 66, 90, 40, "+ Add", C_BTN_TOP, C_TEXT);
    dot(s, 1, 210, 36);
    dot(s, 2, 86, 22);
    dot(s, 3, 40, 52);
    dot(s, 4, 112, 96);
    static const char *l[4] = { "Tap or drag across steps to turn them on", "Tap a channel to pick it. Tap it again for its notes",
        "The light mutes a channel. L+tap it to solo", "+ Add puts a new instrument in the rack" };
    legend(s, l, 4);
}

static void pg_piano(Surf *s)
{
    frame_tabs(s, 34, 20, 188, 82);
    static const char *tl[4] = { "Draw", "Slide", "Sel", "Del" };
    for (int i = 0; i < 4; i++) tab(s, 112 + i * 27, 21, 25, tl[i], i == 2 ? C_ACCENT_DIM : C_BTN_BOT, C_TEXT);
    for (int k = 0; k < 8; k++) gfx_fill(s, 35, 35 + k * 8, 14, 7, (k % 3 == 1) ? KEYC(C_KEY_BLACK) : KEYC(C_KEY_WHITE));
    for (int x = 52; x < 220; x += 21) gfx_vline(s, x, 35, 66, C_PR_BEAT);
    static const int n[6][3] = { { 52, 50, 40 }, { 94, 42, 20 }, { 115, 58, 20 }, { 136, 50, 20 }, { 178, 66, 30 }, { 160, 82, 18 } };
    for (int i = 0; i < 6; i++) gfx_round(s, n[i][0], n[i][1], n[i][2], 6, (i >= 1 && i <= 3) ? C_NOTE_SEL : C_NOTE);
    gfx_round_rect(s, 90, 38, 70, 30, C_TEXT);
    dot(s, 1, 72, 44);
    dot(s, 2, 214, 69);
    dot(s, 3, 90, 38);
    dot(s, 4, 28, 64);
    static const char *l[4] = { "Tap the grid to add a note. Drag a note to move it", "Drag the right end of a note to change its length",
        "Sel: draw a box around notes to move them together", "Tap the keys to hear them. Drag them to scroll" };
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
    dot(s, 3, 47, 31);
    dot(s, 4, 34, 86);
    static const char *l[4] = { "Tap to place the pattern named in the title bar", "Drag the right edge of a clip to make it longer",
        "Tap the ruler to play from there. R+drag sets a loop", "The light mutes a track" };
    legend(s, l, 4);
}

static void pg_pads(Surf *s)
{
    frame_tabs(s, 40, 20, 176, 82);
    static const char *tb[3] = { "Drums", "Chords", "XY" };
    for (int i = 0; i < 3; i++) tab(s, 43 + i * 38, 21, 36, tb[i], i == 0 ? C_ACCENT_DIM : C_BTN_BOT, C_TEXT);
    tab(s, 177, 21, 36, "REC", C_REC, C_TEXT);
    for (int i = 0; i < 8; i++) {
        int x = 48 + (i % 4) * 41, y = 38 + (i / 4) * 31;
        gfx_round(s, x, y, 37, 27, i == 5 ? C_ACCENT : HEXC(0x56626A));
        gfx_grad(s, x + 2, y + 2, 33, 8, HEXC(0x6E7A82), HEXC(0x56626A));
    }
    dot(s, 1, 66, 52);
    dot(s, 2, 222, 27);
    dot(s, 3, 105, 39);
    dot(s, 4, 142, 39);
    static const char *l[4] = { "Tap near the top of a pad to hit it harder", "Tap REC, then START. It counts in, then records",
        "Chords gives you 8 chords in the key you pick", "XY bends a filter and reverb over the whole mix" };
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
            gfx_text(s, F_SMALL, x + 2 + k * 7, 31, t, (i == 0 && k == 0) || (i == 2 && k == 2) ? C_ACCENT : C_TEXT_DIM);
        }
        gfx_fill(s, x + 10, 46, 3, 44, C_BORDER);
        gfx_round(s, x + 5, 56 + (i * 7) % 24, 13, 6, C_BTN_SEL_TOP);
        gfx_fill(s, x + 18, 70 - i * 2, 2, 26 + i * 2, C_GREEN);
    }
    dot(s, 1, 66, 76);
    dot(s, 2, 62, 23);
    dot(s, 3, 44, 92);
    static const char *l[4] = { "Drag a fader to set the volume. The light mutes", "E, D, R: EQ, delay and reverb. Lit means it's on",
        "Tap a strip to edit it on the top screen", "   A channel's mixer track is set in the rack" };
    legend(s, l, 4);
}

static void pg_sounds(Surf *s)
{
    frame_tabs(s, 40, 20, 176, 82);
    tab(s, 150, 21, 30, "Kits", C_BTN_SEL_BOT, C_TEXT);
    static const char *f[4] = { "01 Glo", "02 Plugg", "01 Kick.wav", "02 808.wav" };
    for (int i = 0; i < 4; i++) {
        int y = 35 + i * 12;
        if (i == 2) gfx_fill(s, 41, y, 174, 12, HEXC(0x4A5860));
        gfx_round(s, 46, y + 4, 8, 5, i < 2 ? HEXC(0xC9A65A) : HEXC(0x7FB7D6));
        gfx_text(s, F_SMALL, 58, y, f[i], i < 2 ? HEXC(0xE6D3A3) : C_TEXT);
    }
    tab(s, 44, 87, 50, "Demo loop", C_BTN_BOT, C_TEXT);
    tab(s, 98, 87, 114, "Load kit into rack", C_BTN_SEL_BOT, C_TEXT);
    dot(s, 1, 200, 65);
    dot(s, 2, 192, 27);
    dot(s, 3, 216, 93);
    static const char *l[3] = { "Tap a sound to hear it. Tap it again to load it", "Kits holds the drum kits in dsfl/kits",
        "Load kit into rack puts a kit's sounds on channels" };
    legend(s, l, 3);
}

static void box(Surf *s, int x, int y, const char *t1, const char *t2)
{
    gfx_round(s, x, y, 70, 34, C_BORDER);
    gfx_fill(s, x + 1, y + 1, 68, 32, HEXC(0x2E363B));
    gfx_text_c(s, F_SMALL, x, 70, y + 5, t1, C_TEXT);
    gfx_text_c(s, F_SMALL, x, 70, y + 17, t2, C_TEXT_DIM);
}

static void pg_share(Surf *s)
{
    box(s, 10, 30, "L+X", "Export > Mix");
    box(s, 93, 30, "dsfl/exports", "WAV + picture");
    box(s, 176, 30, "File > Wi-Fi", "on your phone");
    for (int i = 0; i < 2; i++) gfx_tri(s, 84 + i * 83, 43, 5, 8, 0, C_TEXT_DIM);
    dot(s, 1, 10, 30);
    dot(s, 2, 93, 30);
    dot(s, 3, 176, 30);
    gfx_text_c(s, F_SMALL, 0, GW, 76, "SONG mode exports the arrangement. PAT exports a loop.", C_TEXT_DIM);
    static const char *l[3] = { "Press L+X and pick Mix to render a WAV", "It's saved with a picture you can post",
        "Or open File > Wi-Fi and download it on your phone" };
    legend(s, l, 3);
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
    tab(s, 186, 29, 30, "REC", C_REC, C_TEXT);
    dot(s, 1, 180, 34);
    dot(s, 2, 28, 96);
    dot(s, 3, 128, 70);
    static const char *l[4] = { "In tweak mode, tap REC and turn knobs as it plays", "   In Syrum, press R+START, then turn any knob",
        "Each knob you move gets its own lane", "Draw on a lane or drag a point. Y deletes a point" };
    legend(s, l, 4);
}

static void pg_chop(Surf *s)
{
    frame_tabs(s, 34, 20, 188, 82);
    static const char *m[4] = { "4", "8", "16", "Hits" };
    for (int i = 0; i < 4; i++) tab(s, 38 + i * 26, 21, 24, m[i], C_BTN_BOT, C_TEXT);
    for (int x = 38; x < 218; x++) {
        int a = ((x * 37) % 13) + 2;
        if ((x - 38) % 45 < 6) a += 8;
        gfx_vline(s, x, 60 - a, 2 * a, HEXC(0xE6B36A));
    }
    for (int i = 1; i < 4; i++) gfx_vline(s, 38 + i * 45, 36, 49, i == 2 ? C_TEXT : C_ACCENT);
    tab(s, 38, 88, 86, "To piano roll", C_BTN_SEL_BOT, C_TEXT);
    tab(s, 130, 88, 86, "To channels", C_BTN_SEL_BOT, C_TEXT);
    dot(s, 1, 152, 27);
    dot(s, 2, 226, 50);
    dot(s, 3, 28, 92);
    dot(s, 4, 226, 92);
    static const char *l[4] = { "Cut it into 4, 8 or 16 even parts, or on each hit", "Tap a slice to hear it. Drag a line to move it",
        "To piano roll: one channel, slices from C5 up", "To channels: each slice gets its own channel" };
    legend(s, l, 4);
}

static void pg_export(Surf *s)
{
    frame_tabs(s, 40, 20, 176, 82);
    tab(s, 46, 21, 58, "Whole song", C_ACCENT_DIM, C_TEXT);
    tab(s, 107, 21, 64, "This pattern", C_BTN_BOT, C_TEXT);
    static const char *o[3] = { "Mix", "Stems", "MIDI" };
    for (int i = 0; i < 3; i++) {
        gfx_round(s, 50, 38 + i * 21, 150, 17, C_BTN_BOT);
        gfx_text(s, F_SMALL, 60, 40 + i * 21, o[i], C_TEXT);
    }
    dot(s, 1, 182, 27);
    dot(s, 2, 208, 46);
    dot(s, 3, 208, 67);
    dot(s, 4, 208, 88);
    static const char *l[4] = { "The whole song, or only the pattern you're on", "Mix: one WAV, plus a picture to post with it",
        "Stems: one WAV for each mixer track", "MIDI: the notes, to open in FL Studio" };
    legend(s, l, 4);
}

static void about_title(Surf *s)
{
    gfx_text_big(s, F_TITLE, 10, 20, "DS-FL", 2, C_ACCENT, C_ACCENT, HEXC(0x101416), -1000);
    gfx_text(s, F_SMALL, 10, 56, "by y2krazy", C_TEXT);
}

static void pg_about(App *a, Surf *s)
{
    about_title(s);
    gfx_text_fit(s, F_SMALL, 8, 72, 244, "Inspired by FL Studio. Not affiliated with or", C_TEXT);
    gfx_text_fit(s, F_SMALL, 8, 83, 244, "endorsed by Image-Line.", C_TEXT);
    gfx_text_fit(s, F_SMALL, 8, 99, 244, "File > New...: the tutorial, or import a MIDI file", C_ACCENT);
    gfx_text_fit(s, F_SMALL, 8, 111, 244, "Themes: menu > Look", C_ACCENT);
    gfx_text_fit(s, F_SMALL, 8, 125, 244, "Free software, GPL-3.0. Version " DSFL_VERSION, C_TEXT);
}

static const char *const k_more[HELP_PAGES][10] = {
    [HP_BUTTONS] = { "START plays and stops. SELECT flips PAT and SONG", "L+START saves. L+SELECT opens the menu",
            "L+B undoes any edit. R+B redoes it", "L+R goes to the next screen. Or tap one in the dock",
            "X picks the next knob. Left and Right turn it", "   Hold R to turn it faster", "Y with Left or Right changes the pattern",
            "The dock's right button puts the knobs on the", "   touch screen (tweak mode)" },
    [HP_RACK] = { "R+tap a step for a roll: 2, 3 or 4 hits in one step", "Hold L to see velocity bars. Drag them",
            "Drag along a row to paint steps", "Y plays the channel. L+Y clears it in this pattern",
            "Hold a channel for its menu: plugin, render, chop,", "   swing on or off, clear, delete",
            "The orange knob is the channel's volume", "The # box is its mixer track. Tap it, then use the", "   D-pad to pick one" },
    [HP_PIANO] = { "A switches tool: Draw, Slide, Sel, Del", "Slide (or R+tap) makes a note glide into the next",
            "After Sel, the D-pad moves notes and B deletes them", "L+Y copies the notes you picked. R+Y pastes",
            "Up and Down scroll the keys. Hold R to jump an octave", "X picks Vel, Length or Snap for new notes",
            "Long patterns show a page box. Tap the ruler to flip", "The top screen shows the whole pattern" },
    [HP_PLAYLIST] = { "The < > in the title bar picks which pattern you draw", "+Wav places audio clips from rendered channels",
            "Del, or L+drag, erases clips. Cut splits one in two", "L+tap a track light to hear only that track",
            "L+A duplicates the clip at the cursor", "SONG mode plays the playlist. PAT loops one pattern",
            "L+tap the ruler turns the loop off", "Automation lanes sit under the tracks. Drag the", "   track names up to reach them" },
    [HP_PADS] = { "The first 8 channels are on the drum pads", "The buttons play pads 1 to 8 too", "RPT repeats a pad while you hold it",
            "Tap REC twice for REPL: each pass replaces the last", "Chords: pick the key, mode, 7ths and octave",
            "Arp plays the chord up, down or random", "Latch keeps the XY effect on after you let go" },
    [HP_MIXER] = { "M is the master: soft clipper, reverb and delay", "Their knobs are on the top screen",
            "Delay and Verb send the track to those effects", "Sidechain: Duck picks the channel that pushes",
            "   this one down. Amount sets how far, Release", "   how fast it comes back", "L+tap a light to solo a track" },
    [HP_SOUNDS] = { "+ Add has the Sampler, General MIDI, Syrum, your", "   SoundFonts, DS Synth and Wave Draw",
            "Syrum is a wavetable synth. Y goes back to DS-FL", "Drop kit folders in dsfl/kits and WAVs in",
            "   dsfl/samples, or send them over Wi-Fi", "In the Sampler, Chop slices a loop and Tempo Sync", "   fits it to your BPM",
            "Every channel has Pitch, Fine and Drive" },
    [HP_SHARE] = { "File > Wi-Fi shows an address and a QR code. Open", "   it on a phone or laptop on the same Wi-Fi",
            "The page has the mix, stems, MIDI and a ZIP of all", "Drop .mid, .wav or .sf2 files on it to send them", "   to the DS",
            "A MIDI file shows up in File > New... as a new song", "SoundFonts show up in + Add",
            "Keep the Wi-Fi screen open while files move" },
    [HP_AUTO] = { "Up to 8 lanes per song", "Syrum: 55 knobs can record. Switches and lists can't",
            "Del tool, then tap a lane's name to delete the lane", "REC switches to SONG mode: lanes follow the song",
            "Recording over a lane replaces only the part where", "   you move the knob" },
};

static int has_more(int pg) { return k_more[pg][0] != NULL; }

static void pg_more(Surf *s, int pg)
{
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
        case HP_EXPORT: pg_export(s); break;
        default: pg_about(a, s); break;
        }
    ui_button(s, 4, BTN_Y + 2, 26, 16, NULL, 0);
    gfx_tri(s, 14, BTN_Y + 6, 5, 8, 1, C_TEXT);
    ui_button(s, 226, BTN_Y + 2, 26, 16, NULL, 0);
    gfx_tri(s, 237, BTN_Y + 6, 5, 8, 0, C_TEXT);
    int more = has_more(pg), tw0 = more ? 140 : 192;
    gfx_text_c(s, F_SMALL, 32, tw0, BTN_Y + 1, k_title[pg], C_TEXT);
    int dx = 32 + tw0 / 2 - HELP_PAGES * 4;
    for (int i = 0; i < HELP_PAGES; i++) gfx_disc(s, dx + i * 8 + 4, BTN_Y + 15, 2, i == pg ? C_ACCENT : HEXC(0x56626A));
    if (more) ui_button(s, 174, BTN_Y + 2, 50, 16, a->helpMore ? "Picture" : "More (A)", a->helpMore);
}

int help_tick(App *a, Surf *s)
{
    (void)a;
    (void)s;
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
