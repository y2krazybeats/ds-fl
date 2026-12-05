#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "skin.h"
#include "audio_ds.h"
#include "ui.h"

#define GRID_Y (TITLE_H + 1)
#define PAD_W SX(64)
#define PAD_H ((DOCK_Y - GRID_Y) / 4)
#define REC_X SX(120) // REC button
#define TB ((TITLE_H - 16) / 2)
#define AT(x, a, w) ((x) >= SX(a) && (x) < SX(a) + SX(w)) // inside a button laid out at (a, w)
#define OV_X TX(9) // top-screen panels

static const char *k_rate[5] = { "Off", "1/8", "1/16", "1/32", "1/16T" };
static const int k_rateTicks[5] = { 0, 48, 24, 12, 16 };
static const int k_keyPad[8] = { KEY_LEFT, KEY_UP, KEY_RIGHT, KEY_DOWN, KEY_Y, KEY_X, KEY_A, KEY_B };
static const char *k_keyName[8] = { "<", "^", ">", "v", "Y", "X", "A", "B" };

static int slicer_ch(App *a)
{
    int c = a->padSlicer;
    return (c >= 0 && c < a->proj.numChannels && a->proj.ch[c].type == CH_SLICER && a->proj.ch[c].nSlices) ? c : -1;
}
static int pads(App *a)
{
    int sc = slicer_ch(a);
    if (sc >= 0) return a->proj.ch[sc].nSlices;
    return a->proj.numChannels < 16 ? a->proj.numChannels : 16;
}

static void replace_take(App *a, int ch)
{
    if (a->padRec != 2 || ch < 0 || ch >= DSFL_CHANNELS) return;
    Project *p = &a->proj;
    uint32_t len = (uint32_t)p->pat[p->curPat].lenSteps * DSFL_TICKS_PER_STEP;
    uint32_t pass = a->tr.abs / (len ? len : 384) + 1;
    if (a->recPass[ch] == pass) return;
    a->recPass[ch] = pass;
    pr_clear_marks(a);
    app_lock();
    engine_clear_channel(p, p->curPat, ch);
    app_unlock();
}

static void record_hit(App *a, int ch, int vel, uint32_t atAbs, int fromRepeat)
{
    if (!a->padRec || !a->tr.playing || a->tr.countIn) return;
    Project *p = &a->proj;
    int key = DSFL_ROOT_KEY, sc = slicer_ch(a);
    if (sc >= 0) {
        key = DSFL_ROOT_KEY + ch;
        ch = sc;
    }
    replace_take(a, ch);
    Pattern *pt = &p->pat[p->curPat];
    uint32_t len = (uint32_t)pt->lenSteps * DSFL_TICKS_PER_STEP;
    int lat = fromRepeat ? 0 : (int)(512u * p->bpm * 96u / (audio_rate() * 60u));
    int32_t t = (int32_t)(atAbs % len) - 1 - lat;
    while (t < 0) t += (int32_t)len;
    int step = fromRepeat ? t / DSFL_TICKS_PER_STEP : (t + DSFL_TICKS_PER_STEP / 2) / DSFL_TICKS_PER_STEP;
    if (step >= pt->lenSteps) step = 0;
    app_lock();
    if (p->notesIn[p->curPat][ch] || sc >= 0) {
        if (engine_note_at(p, p->curPat, ch, step * DSFL_TICKS_PER_STEP, key) < 0) {
            Note n = { (uint16_t)(step * DSFL_TICKS_PER_STEP), DSFL_TICKS_PER_STEP, (uint8_t)key, (uint8_t)vel, (uint8_t)ch, p->curPat, 0,
                { 0, 0, 0 } };
            engine_note_add(p, &n);
        }
    } else {
        Step *sp = &pt->steps[ch][step];
        if (fromRepeat && step == a->padLastStep && ch == a->padLastCh) {
            if (sp->on < DSFL_MAX_ROLL) sp->on++;
        } else if (!sp->on || fromRepeat) sp->on = 1;
        a->padLastStep = step;
        a->padLastCh = ch;
        sp->vel = (uint8_t)vel;
    }
    app_unlock();
    a->dirtyTop = 1;
    a->undoStale = 1;
}

static void hit(App *a, int pad, int vel)
{
    if (pad < 0 || pad >= pads(a)) return;
    int sc = slicer_ch(a);
    if (sc >= 0) {
        audio_trigger(sc, pad);
        a->padLastStep = -1;
        record_hit(a, pad, vel, a->tr.abs, 0);
        if (a->padHit >= 0 && a->padHit < 16) a->padDirty |= (uint16_t)(1u << a->padHit);
        a->padHit = pad;
        a->padDirty |= (uint16_t)(1u << pad);
        return;
    }
    if (pad != a->sel) {
        if (a->sel < 16) a->padDirty |= (uint16_t)(1u << a->sel);
        a->sel = pad;
        a->prSel = -1;
        a->dirtyBar = 1;
        a->dirtyTop = 1;
    }
    audio_trigger(pad, 0);
    a->padLastStep = -1;
    record_hit(a, pad, vel, a->tr.abs, 0);
    int rt = k_rateTicks[a->padRepeat];
    if (rt) {
        audio_set_repeat(pad, rt, vel);
        a->padSlot = 0xFFFFFFFFu;
    }
    a->padDirty |= (uint16_t)(1u << pad);
}

static void release(App *a)
{
    audio_set_repeat(-1, 0, 0);
    if (a->padMode == 0) {
        if (a->padHeld >= 0 && a->padHeld < 16) a->padDirty |= (uint16_t)(1u << a->padHeld);
        if (a->padKey >= 0 && a->padKey < 16) a->padDirty |= (uint16_t)(1u << a->padKey);
        if (a->padHit >= 0 && a->padHit < 16) a->padDirty |= (uint16_t)(1u << a->padHit);
    } else a->dirtyBot = 1;
}

#define N_SCALES 9
static const int8_t k_scales[N_SCALES][7] = {
    { 0, 2, 4, 5, 7, 9, 11 },
    { 0, 2, 3, 5, 7, 8, 10 },
    { 0, 2, 3, 5, 7, 8, 11 },
    { 0, 2, 3, 5, 7, 9, 11 },
    { 0, 2, 3, 5, 7, 9, 10 },
    { 0, 1, 3, 5, 7, 8, 10 },
    { 0, 2, 4, 6, 7, 9, 11 },
    { 0, 2, 4, 5, 7, 9, 10 },
    { 0, 1, 3, 5, 6, 8, 10 },
};
static const char *k_scaleName[N_SCALES] = { "Major", "Minor", "Harm", "Melod", "Dorian", "Phryg", "Lydian", "Mixo", "Locrian" };
static const char *k_typeName[3] = { "Triad", "7th", "9th" };
static const char *k_note[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const char *k_flat[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
static int use_flats(const App *a)
{
    return (a->chScale != 0 && a->chScale != 6 && a->chScale != 7) || a->chKey == 1 || a->chKey == 3 || a->chKey == 5 || a->chKey == 8 ||
           a->chKey == 10;
}
static const char *k_roman[8] = { "I", "II", "III", "IV", "V", "VI", "VII", "I" };

static int chord_notes(App *a, int d, int8_t *out)
{
    const int8_t *sc = k_scales[a->chScale];
    int n = 3 + a->chType;
    int root = (a->chOct - 5) * 12 + a->chKey;
    for (int i = 0; i < n; i++) {
        int deg = d + 2 * i;
        out[i] = (int8_t)(root + sc[deg % 7] + 12 * (deg / 7));
    }
    return n;
}

static void chord_name(App *a, int d, char *b, int len)
{
    int8_t nn[5];
    int n = chord_notes(a, d, nn);
    int third = nn[1] - nn[0], fifth = nn[2] - nn[0];
    int rootPc = ((nn[0] % 12) + 12) % 12;
    const char *q = third == 3 ? (fifth == 6 ? "dim" : "m") : (fifth == 8 ? "aug" : "");
    const char *ext = "";
    if (n >= 4) {
        int sev = nn[3] - nn[0];
        if (third == 4 && sev == 11) {
            q = "maj";
            ext = "7";
        } else if (third == 3 && fifth == 6 && sev == 10) {
            q = "m7b5";
            ext = "";
        } else ext = "7";
        if (n == 5) ext = (third == 4 && sev == 11) ? "9" : "9";
    }
    snprintf(b, len, "%s%s%s", use_flats(a) ? k_flat[rootPc] : k_note[rootPc], q, ext);
}

static void chord_on(App *a, int d, int vel)
{
    Project *p = &a->proj;
    int ch = a->sel;
    a->chHeld = d;
    a->chN = chord_notes(a, d, a->chSemis);
    for (int i = 0; i < a->chN; i++) {
        audio_hold(ch, a->chSemis[i], vel, 1);
        a->chNote[i] = -1;
    }
    if (a->padRec && a->tr.playing && !a->tr.countIn) {
        replace_take(a, ch);
        Pattern *pt = &p->pat[p->curPat];
        uint32_t len = (uint32_t)pt->lenSteps * DSFL_TICKS_PER_STEP;
        int lat = (int)(512u * p->bpm * 96u / (audio_rate() * 60u));
        int32_t t = (int32_t)(a->tr.abs % len) - 1 - lat;
        while (t < 0) t += (int32_t)len;
        int step = (t + DSFL_TICKS_PER_STEP / 2) / DSFL_TICKS_PER_STEP;
        if (step >= pt->lenSteps) step = 0;
        a->chStart = (int)a->tr.abs;
        app_lock();
        for (int i = 0; i < a->chN; i++) {
            Note nt = { (uint16_t)(step * DSFL_TICKS_PER_STEP), DSFL_TICKS_PER_STEP, (uint8_t)(DSFL_ROOT_KEY + a->chSemis[i]), (uint8_t)vel,
                (uint8_t)ch, p->curPat, 0, { 0, 0, 0 } };
            a->chNote[i] = (int16_t)engine_note_add(p, &nt);
        }
        app_unlock();
        a->dirtyTop = 1;
    }
}

static void chord_off(App *a)
{
    audio_set_vibrato(-1, 0);
    a->vibEnergy = 0;
    if (a->chHeld < 0) return;
    Project *p = &a->proj;
    for (int i = 0; i < a->chN; i++) audio_hold(a->sel, a->chSemis[i], 0, 0);
    int held = (int)a->tr.abs - a->chStart, steps = (held + DSFL_TICKS_PER_STEP / 2) / DSFL_TICKS_PER_STEP;
    if (steps < 1) steps = 1;
    app_lock();
    for (int i = 0; i < a->chN; i++) {
        int k = a->chNote[i];
        if (k >= 0 && k < p->noteCount) {
            Note *n = &p->notes[k];
            int max = p->pat[p->curPat].lenSteps * DSFL_TICKS_PER_STEP - n->start;
            n->len = (uint16_t)(steps * DSFL_TICKS_PER_STEP < max ? steps * DSFL_TICKS_PER_STEP : max);
        }
        a->chNote[i] = -1;
    }
    app_unlock();
    a->chHeld = -1;
    a->dirtyBot = 1;
    a->dirtyTop = 1;
}

#define XY_Y0 (TITLE_H + 1)
#define XY_H (DOCK_Y - XY_Y0)
static const int k_xyRes[3] = { 20, 70, 110 };

static void xy_apply(App *a)
{
    int cut = a->xyActive ? a->xyX * 175 / 255 : 175;
    int thr = a->xyActive ? (XY_H - 1 - a->xyY) * 110 / (XY_H - 1) : 0;
    audio_set_xy(a->xyActive, cut, k_xyRes[a->xyRes], thr);
}

static void tabs(App *a, Surf *s)
{
    static const char *t[3] = { "Drums", "Chords", "XY" };
    gfx_grad(s, 0, 0, s->w, TITLE_H - 1, C_TITLE_TOP, C_TITLE_BOT);
    gfx_hline(s, 0, TITLE_H - 1, s->w, C_BORDER);
    for (int i = 0; i < 3; i++) ui_button(s, SX(2 + i * 38), TB + 1, SX(37), 13, t[i], a->padMode == i);
    if (a->padMode != 2) {
        ui_button(s, REC_X, TB + 1, 38, 13, NULL, a->padRec != 0);
        gfx_disc(s, REC_X + 8, TB + 7, 3, a->padRec ? C_REC : HEXC(0x7D868C));
        gfx_text(s, F_SMALL, REC_X + 14, TB + 1, a->padRec == 2 ? "REPL" : "REC", a->padRec ? C_REC : C_TEXT);
    }
}

static void draw_pad(App *a, Surf *s, int i)
{
    Project *p = &a->proj;
    char t[16];
    int sc = slicer_ch(a), n = pads(a);
    int x = (i % 4) * PAD_W, y = GRID_Y + (3 - i / 4) * PAD_H;
    int on = i < n;
    gfx_fill(s, x, y, PAD_W, PAD_H, HEXC(0x1E2427));
    if (sc >= 0) {
        int lit = on && (a->padHit == i && (a->padHeld == i || a->padKey == i));
        Col base = !on ? HEXC(0x2A3237) : HEXC(0x6A5432);
        if (lit) base = gfx_mix(base, HEXC(0xFFD9A0), 9);
        gfx_round(s, x + 2, y + 2, PAD_W - 4, PAD_H - 4, C_BORDER);
        gfx_grad(s, x + 3, y + 3, PAD_W - 6, PAD_H - 6, gfx_mix(base, HEXC(0xFFFFFF), 2), base);
        if (!on) return;
        snprintf(t, sizeof(t), "Slice %d", i + 1);
        gfx_text_fit(s, F_SMALL, x + 6, y + 4, PAD_W - 12, t, HEXC(0xFFFFFF));
        gfx_text_r(s, F_SMALL, x + PAD_W - 6, y + PAD_H - 16, p->ch[sc].name, gfx_mix(base, HEXC(0xFFFFFF), 7));
        if (i < 8) gfx_text(s, F_SMALL, x + 6, y + PAD_H - 16, k_keyName[i], gfx_mix(base, HEXC(0xFFFFFF), 6));
        return;
    }
    if (!on) {
        gfx_round(s, x + 2, y + 2, PAD_W - 4, PAD_H - 4, HEXC(0x262D31));
        gfx_round_rect(s, x + 2, y + 2, PAD_W - 4, PAD_H - 4, HEXC(0x2E363B));
        if (sc < 0 && n < DSFL_CHANNELS) {
            int cx = x + PAD_W / 2, cy = y + PAD_H / 2;
            gfx_fill(s, cx - 4, cy, 9, 1, HEXC(0x56626A));
            gfx_fill(s, cx, cy - 4, 1, 9, HEXC(0x56626A));
        }
        return;
    }
    int lit = a->flash[i] || a->padHeld == i || a->padKey == i;
    const Channel *c = &p->ch[i];
    Col base = !on                     ? HEXC(0x2A3237)
               : c->type == CH_SYNTH   ? HEXC(0x3E5F73)
               : c->type == CH_ROMPLER ? HEXC(0x46663F)
               : c->type == CH_SLICER  ? HEXC(0x6A5432)
               : c->type == CH_DRAW    ? HEXC(0x6E3E5E)
               : c->type == CH_SYRUM   ? HEXC(0x2E4F6E)
                                       : HEXC(0x5A4A36);
    if (lit) base = gfx_mix(base, HEXC(0xFFD9A0), 9);
    gfx_round(s, x + 2, y + 2, PAD_W - 4, PAD_H - 4, C_BORDER);
    gfx_grad(s, x + 3, y + 3, PAD_W - 6, PAD_H - 6, gfx_mix(base, HEXC(0xFFFFFF), 2), base);
    if (i == a->sel && on) gfx_round_rect(s, x + 2, y + 2, PAD_W - 4, PAD_H - 4, C_ACCENT);
    if (!on) return;
    gfx_text_fit(s, F_SMALL, x + 6, y + 4, PAD_W - 12, c->name, c->mute ? C_TEXT_DIM : HEXC(0xFFFFFF));
    snprintf(t, sizeof(t), "%d", i + 1);
    gfx_text_r(s, F_SMALL, x + PAD_W - 6, y + PAD_H - 16, t, gfx_mix(base, HEXC(0xFFFFFF), 7));
    if (i < 8) gfx_text(s, F_SMALL, x + 6, y + PAD_H - 16, k_keyName[i], gfx_mix(base, HEXC(0xFFFFFF), 6));
}

static void draw_drums(App *a, Surf *s)
{
    Project *p = &a->proj;
    int sc = slicer_ch(a);
    gfx_text(s, F_SMALL, SX(160), TB + 1, "RPT", C_TEXT_DIM);
    ui_button(s, SX(182), TB + 1, SX(44), 13, sc >= 0 ? "-" : k_rate[a->padRepeat], a->padRepeat != 0 && sc < 0);
    int anySl = 0;
    for (int c = 0; c < p->numChannels; c++)
        if (p->ch[c].type == CH_SLICER) anySl = 1;
    if (anySl) ui_button(s, s->w - 28, TB + 1, 26, 13, "Slc", sc >= 0);
    gfx_fill(s, 0, TITLE_H, s->w, DOCK_Y - TITLE_H, HEXC(0x1E2427));
    for (int i = 0; i < 16; i++) draw_pad(a, s, i);
    a->padDirty = 0;
}

int pads_partial(App *a, Surf *s)
{
    if (!a->padDirty || a->padMode != 0) {
        a->padDirty = 0;
        return 0;
    }
    for (int i = 0; i < 16; i++)
        if (a->padDirty & (1u << i)) {
            draw_pad(a, s, i);
            int y = GRID_Y + (3 - i / 4) * PAD_H;
            ui_rows(s, y, y + PAD_H);
        }
    a->padDirty = 0;
    return 1;
}

#define CH_ROW1 (TITLE_H + 1)
#define CH_ROW2 (TITLE_H + SY(19))
#define CH_PADY (TITLE_H + SY(37))
#define CH_PADH ((DOCK_Y - CH_PADY) / 2)

static void arrows(Surf *s, int x, int y, int w, const char *val, Col c)
{
    ui_button(s, x, y, 12, 16, NULL, 0);
    gfx_tri(s, x + 4, y + 5, 4, 6, 1, C_TEXT);
    gfx_text_c(s, F_SMALL, x + 12, w - 24, y + 2, val, c);
    ui_button(s, x + w - 12, y, 12, 16, NULL, 0);
    gfx_tri(s, x + w - 8, y + 5, 4, 6, 0, C_TEXT);
}

static void draw_chords(App *a, Surf *s)
{
    const Channel *c = &a->proj.ch[a->sel];
    char t[24];
    gfx_fill(s, 0, TITLE_H, s->w, DOCK_Y - TITLE_H, HEXC(0x1E2427));
    gfx_text_fit(s, F_SMALL, s->w - 56, TB + 1, 54, c->name, C_ACCENT);
    gfx_text(s, F_SMALL, 2, CH_ROW1 + 1, "KEY", C_TEXT_DIM);
    arrows(s, SX(22), CH_ROW1, SX(46), k_note[a->chKey], C_TEXT);
    ui_button(s, SX(71), CH_ROW1, SX(40), 16, k_scaleName[a->chScale], 0);
    ui_button(s, SX(113), CH_ROW1, SX(38), 16, k_typeName[a->chType], 0);
    gfx_text(s, F_SMALL, SX(156), CH_ROW1 + 1, "OCT", C_TEXT_DIM);
    snprintf(t, sizeof(t), "%d", a->chOct);
    arrows(s, SX(178), CH_ROW1, SX(40), t, C_TEXT);
    gfx_text(s, F_SMALL, 2, CH_ROW2 + 1, "ARP", c->arpMode ? C_ACCENT : C_TEXT_DIM);
    ui_button(s, SX(22), CH_ROW2, SX(46), 16, engine_arp_mode_name(c->arpMode), c->arpMode != 0);
    ui_button(s, SX(70), CH_ROW2, SX(38), 16, engine_arp_rate_name(c->arpRate), 0);
    snprintf(t, sizeof(t), "%d oct", c->arpOct ? c->arpOct : 1);
    ui_button(s, SX(110), CH_ROW2, SX(38), 16, t, 0);
    gfx_text(s, F_SMALL, SX(152), CH_ROW2 + 1, "GATE", C_TEXT_DIM);
    snprintf(t, sizeof(t), "%d%%", c->arpGate);
    arrows(s, SX(178), CH_ROW2, SX(52), t, C_TEXT);
    for (int d = 0; d < 8; d++) {
        int x = (d % 4) * PAD_W, y = CH_PADY + (1 - d / 4) * CH_PADH, lit = a->chHeld == d;
        Col base = d == 0 || d == 7 ? HEXC(0x6A4B2A) : HEXC(0x3E4A55);
        if (lit) base = gfx_mix(base, HEXC(0xFFD9A0), 9);
        gfx_round(s, x + 2, y + 2, PAD_W - 4, CH_PADH - 4, C_BORDER);
        gfx_grad(s, x + 3, y + 3, PAD_W - 6, CH_PADH - 6, gfx_mix(base, HEXC(0xFFFFFF), 2), base);
        chord_name(a, d, t, sizeof(t));
        gfx_text_c(s, F_TITLE, x, PAD_W, y + CH_PADH / 5, t, HEXC(0xFFFFFF));
        gfx_text(s, F_SMALL, x + 6, y + 3, k_roman[d], gfx_mix(base, HEXC(0xFFFFFF), 7));
        gfx_text_r(s, F_SMALL, x + PAD_W - 6, y + CH_PADH - 16, k_keyName[d], gfx_mix(base, HEXC(0xFFFFFF), 6));
    }
}

static void draw_xy(App *a, Surf *s)
{
    ui_button(s, SX(120), TB + 1, SX(44), 13, "LATCH", a->xyLatch);
    static const char *rn[3] = { "RES lo", "RES mid", "RES hi" };
    ui_button(s, SX(168), TB + 1, SX(50), 13, rn[a->xyRes], 0);
    gfx_fill(s, 0, XY_Y0, s->w, XY_H, HEXC(0x161B1E));
    for (int i = 1; i < 8; i++) gfx_vline(s, i * s->w / 8, XY_Y0, XY_H, HEXC(0x232B30));
    for (int i = 1; i < 6; i++) gfx_hline(s, 0, XY_Y0 + i * XY_H / 6, s->w, HEXC(0x232B30));
    gfx_text(s, F_SMALL, 4, DOCK_Y - 13, "dark   <-  FILTER  ->   open", C_TEXT_DIM);
    gfx_text(s, F_SMALL, 4, XY_Y0 + 2, "SPACE (delay + reverb throw)", C_TEXT_DIM);
    int x = SX(a->xyX), y = XY_Y0 + a->xyY; // xyX is 0..255 whatever the screen width
    Col c = a->xyActive ? C_ACCENT : HEXC(0x5A666E);
    gfx_vline(s, x, XY_Y0, XY_H, gfx_mix(HEXC(0x161B1E), c, 5));
    gfx_hline(s, 0, y, s->w, gfx_mix(HEXC(0x161B1E), c, 5));
    gfx_disc(s, x, y, 9, gfx_mix(HEXC(0x161B1E), c, 6));
    gfx_disc(s, x, y, 5, c);
}

void pads_draw(App *a, Surf *s)
{
    tabs(a, s);
    if (a->padMode == 1) draw_chords(a, s);
    else if (a->padMode == 2) draw_xy(a, s);
    else draw_drums(a, s);
}

void pads_top(App *a, Surf *s)
{
    Project *p = &a->proj;
    const Pattern *pt = &p->pat[p->curPat];
    char t[48];
    if (a->padMode == 2) {
        ui_window(s, TOP_WX, TOP_WY, TOP_WW, TOP_WH, "XY performance - whole mix");
        int cut = a->xyActive ? a->xyX * 100 / 255 : 100, thr = a->xyActive ? (XY_H - 1 - a->xyY) * 100 / (XY_H - 1) : 0;
        int ky = TOP_WY + (a->tut ? SY(41) : SY(77)), kr = a->tut ? 12 : 18;
        ui_knob(s, TX(70), ky, kr, "FILTER", NULL, cut, 0, 100, 0, a->xyActive);
        ui_knob(s, TX(180), ky, kr, "SPACE", NULL, thr, 0, 100, 0, a->xyActive);
        if (!a->tut)
            gfx_text_fit(s, F_SMALL, OV_X + 1, TOP_WY + TOP_WH - 27, TW - 20,
                    a->xyLatch ? "LATCH on: the sweep stays when you let go" : "Let go and the mix snaps back (LATCH keeps it)",
                    C_TEXT_DIM);
        return;
    }
    if (a->padMode == 1) {
        snprintf(t, sizeof(t), "Chords - %s %s  into %s%s", k_note[a->chKey], k_scaleName[a->chScale], p->ch[a->sel].name,
                a->padRec ? "  (REC)" : "");
        ui_window(s, TOP_WX, TOP_WY, TOP_WW, TOP_WH, t);
        int ky = TOP_WY + 21, kh = SY(44), kw = TX(11), kx = TX(12);
        int8_t nn[5];
        int n = chord_notes(a, a->chHeld >= 0 ? a->chHeld : 0, nn);
        int k0 = 12 * (a->chOct - 5);
        static const int wpc[7] = { 0, 2, 4, 5, 7, 9, 11 };
        for (int pass = 0; pass < 2; pass++)
            for (int o = 0; o < 3; o++)
                for (int w = 0; w < 7; w++) {
                    int x = kx + (o * 7 + w) * kw;
                    if (pass == 0) {
                        int semi = k0 + o * 12 + wpc[w], on = 0;
                        for (int j = 0; j < n; j++)
                            if (nn[j] == semi) on = 1;
                        gfx_fill(s, x, ky, kw - 1, kh, on ? C_ACCENT : KEYC(HEXC(0xD8DDE0)));
                    } else if (w != 2 && w != 6) {
                        int semi = k0 + o * 12 + wpc[w] + 1, on = 0;
                        for (int j = 0; j < n; j++)
                            if (nn[j] == semi) on = 1;
                        gfx_fill(s, x + kw * 7 / 11, ky, kw * 7 / 11, SY(27), on ? HEXC(0xFFB050) : KEYC(HEXC(0x1A1F22)));
                    }
                }
        char nm[16];
        chord_name(a, a->chHeld >= 0 ? a->chHeld : 0, nm, sizeof(nm));
        gfx_text(s, F_TITLE, kx, ky + kh + 10, nm, HEXC(0xFFFFFF));
        const Channel *c = &p->ch[a->sel];
        snprintf(t, sizeof(t), "ARP %s %s %d oct, gate %d%%", engine_arp_mode_name(c->arpMode), engine_arp_rate_name(c->arpRate), c->arpOct,
                c->arpGate);
        gfx_text_fit(
                s, F_SMALL, kx, ky + kh + 36, TW - 20, c->arpMode ? t : "ARP off: chords play as held", c->arpMode ? C_ACCENT : C_TEXT_DIM);
        gfx_text_fit(s, F_SMALL, kx, ky + kh + 52, TW - 20,
                c->type == CH_SAMPLER ? "Tip: chords sound best on a synth or Rompler" : "Buttons play chords 1-8:  < ^ > v  Y X A B",
                C_TEXT_DIM);
        return;
    }
    snprintf(t, sizeof(t), "Drum pads - %s%s", pt->name, a->padRec ? "  (recording)" : "");
    ui_window(s, TOP_WX, TOP_WY, TOP_WW, TOP_WH, t);
    const int gx0 = TX(50), gx1 = TW - 11, rh = SY(11);
    int n = pads(a), rows = n < 8 ? n : 8, len = pt->lenSteps, cw = (gx1 - gx0) / len;
    if (cw < 3) cw = 3;
    ui_panel(s, OV_X, TOP_WY + 17, TW - 2 * OV_X, 8 * rh + 4);
    for (int r = 0; r < rows; r++) {
        int ch = r, y = TOP_WY + 19 + r * rh;
        {
            char nm[16];
            gfx_text(s, F_SMALL, OV_X + 2, y + rh - 13, ui_fit_name(p->ch[ch].name, gx0 - 14, nm, sizeof(nm)), C_TEXT_DIM);
        }
        for (int st = 0; st < len && gx0 + st * cw < gx1; st++) {
            const Step *sp = &pt->steps[ch][st];
            int notes = p->notesIn[p->curPat][ch] && engine_note_at(p, p->curPat, ch, st * DSFL_TICKS_PER_STEP, DSFL_ROOT_KEY) >= 0;
            Col c = (sp->on || notes) ? C_ACCENT : ((st / 4) & 1) ? HEXC(0x34404A) : HEXC(0x2B353C);
            gfx_fill(s, gx0 + st * cw, y + 1, cw - 1, rh - 3, c);
        }
    }
    if (a->padRec)
        gfx_text_fit(s, F_SMALL, OV_X + 1, TOP_WY + TOP_WH - 25, TW - 20,
                a->padRec == 2 ? "REPLACE: your first hit each pass wipes that part" : "REC: each pass layers more hits", C_REC);
}

static int pad_at(int x, int y)
{
    if (y < GRID_Y || y >= GRID_Y + 4 * PAD_H) return -1;
    return (3 - (y - GRID_Y) / PAD_H) * 4 + x / PAD_W;
}

static int chord_at(int x, int y)
{
    if (y < CH_PADY || y >= CH_PADY + 2 * CH_PADH) return -1;
    return (1 - (y - CH_PADY) / CH_PADH) * 4 + x / PAD_W;
}

static void cycle_arp(App *a, int what, int dir)
{
    Channel *c = &a->proj.ch[a->sel];
    app_lock();
    if (what == 0) c->arpMode = (uint8_t)((c->arpMode + ARP_MODES + dir) % ARP_MODES);
    else if (what == 1) c->arpRate = (uint8_t)((c->arpRate + ARP_RATES + dir) % ARP_RATES);
    else if (what == 2) c->arpOct = (uint8_t)(c->arpOct % 3 + 1);
    else {
        int g = c->arpGate + dir * 10;
        c->arpGate = (uint8_t)(g < 10 ? 10 : g > 100 ? 100 : g);
    }
    app_unlock();
}

static void chords_touch_settings(App *a, int x, int y, int in_l_held)
{
    if (y < CH_ROW2) {
        if (x >= SX(22) && x < SX(22) + 12) a->chKey = (a->chKey + 11) % 12;
        else if (x >= SX(22) + SX(46) - 12 && x < SX(22) + SX(46)) a->chKey = (a->chKey + 1) % 12;
        else if (AT(x, 71, 40)) a->chScale = (a->chScale + ((in_l_held) ? N_SCALES - 1 : 1)) % N_SCALES;
        else if (AT(x, 113, 38)) a->chType = (a->chType + 1) % 3;
        else if (x >= SX(178) && x < SX(178) + 12) {
            if (a->chOct > 2) a->chOct--;
        } else if (x >= SX(178) + SX(40) - 12 && x < SX(178) + SX(40)) {
            if (a->chOct < 7) a->chOct++;
        }
    } else {
        if (AT(x, 22, 46)) cycle_arp(a, 0, 1);
        else if (AT(x, 70, 38)) cycle_arp(a, 1, 1);
        else if (AT(x, 110, 38)) cycle_arp(a, 2, 1);
        else if (x >= SX(178) && x < SX(178) + 12) cycle_arp(a, 3, -1);
        else if (x >= SX(178) + SX(52) - 12 && x < SX(178) + SX(52)) cycle_arp(a, 3, 1);
    }
    ui_mark_all(a);
}

void pads_touch(App *a, Input *in)
{
    if (in->tup) {
        if (a->padHeld >= 0) {
            a->padDirty |= (uint16_t)(1u << (a->padHeld & 15));
            a->padHeld = -1;
            release(a);
        }
        if (a->chHeld >= 0) chord_off(a);
        if (a->padMode == 2 && a->xyActive && !a->xyLatch) {
            a->xyActive = 0;
            xy_apply(a);
            a->dirtyBot = 1;
            a->dirtyTop = 1;
        }
        return;
    }
    int x = in->tx, y = in->ty;
    if (in->tdown && y < TITLE_H) {
        if (x < SX(116)) {
            int m = x / SX(38) > 2 ? 2 : x / SX(38);
            if (m != a->padMode) {
                if (a->padMode == 2 && !a->xyLatch) {
                    a->xyActive = 0;
                    xy_apply(a);
                }
                a->padMode = m;
            }
        } else if (a->padMode != 2 && x >= REC_X && x < REC_X + 38) {
            a->padRec = (a->padRec + 1) % 3;
            memset(a->recPass, 0, sizeof(a->recPass));
            app_status(a, a->padRec == 1   ? "REC (layer): each pass adds to what's there"
                          : a->padRec == 2 ? "REC (replace): your first hit wipes that part"
                                           : "REC off");
        } else if (a->padMode == 0 && x >= LW - 28) {
            if (slicer_ch(a) >= 0) {
                a->padSlicer = -1;
                app_status(a, "Pads play channels");
            } else {
                int c = a->proj.ch[a->sel].type == CH_SLICER ? a->sel : -1;
                for (int i = 0; i < a->proj.numChannels && c < 0; i++)
                    if (a->proj.ch[i].type == CH_SLICER) c = i;
                a->padSlicer = c;
                if (c >= 0) {
                    act_select_channel(a, c);
                    app_status(a, "Pads play the slices");
                } else app_status(a, "Chop a sample first (Sampler window)");
            }
        } else if (a->padMode == 0 && AT(x, 182, 44)) {
            if (slicer_ch(a) >= 0) {
                ui_mark_all(a);
                return;
            }
            a->padRepeat = (a->padRepeat + 1) % 5;
            app_status(a, a->padRepeat ? "Note repeat: hold a pad for rolls" : "Note repeat off");
        } else if (a->padMode == 2 && AT(x, 120, 44)) {
            a->xyLatch ^= 1;
            if (!a->xyLatch) {
                a->xyActive = 0;
                xy_apply(a);
            }
        } else if (a->padMode == 2 && AT(x, 168, 50)) {
            a->xyRes = (a->xyRes + 1) % 3;
            xy_apply(a);
        }
        ui_mark_all(a);
        return;
    }
    if (a->padMode == 2) {
        if (in->startY < XY_Y0) return;
        int nx = x * 256 / LW, ny = y - XY_Y0;
        nx = nx < 0 ? 0 : nx > 255 ? 255 : nx;
        ny = ny < 0 ? 0 : ny > XY_H - 1 ? XY_H - 1 : ny;
        if (nx != a->xyX || ny != a->xyY || !a->xyActive) {
            a->xyX = nx;
            a->xyY = ny;
            a->xyActive = 1;
            xy_apply(a);
            a->dirtyBot = 1;
            if ((a->frameNo & 3) == 0) a->dirtyTop = 1;
        }
        return;
    }
    if (a->padMode == 1 && a->chHeld >= 0 && !in->tdown) {
        int dx = x - a->vibX, dir = dx > 1 ? 1 : dx < -1 ? -1 : 0;
        a->vibX = x;
        a->vibEnergy = a->vibEnergy * 13 / 16;
        if (dir) {
            a->vibEnergy += (dx < 0 ? -dx : dx) * 4;
            if (a->vibDir && dir != a->vibDir) a->vibEnergy += 24;
            a->vibDir = dir;
        }
        int depth = a->vibEnergy / 4;
        audio_set_vibrato(a->sel, depth > 60 ? 60 : depth);
        return;
    }
    if (!in->tdown) return;
    if (a->padMode == 1) {
        if (y < CH_PADY) {
            chords_touch_settings(a, x, y, (in->held & KEY_L) != 0);
            return;
        }
        int d = chord_at(x, y);
        if (d < 0) return;
        int vel = 127 - ((y - CH_PADY) % CH_PADH) * 50 / CH_PADH;
        chord_off(a);
        a->vibX = x;
        a->vibDir = 0;
        a->vibEnergy = 0;
        chord_on(a, d, vel);
        a->dirtyBot = 1;
        a->dirtyTop = 1;
        return;
    }
    int pad = pad_at(x, y);
    if (pad >= 0 && pad >= pads(a) && slicer_ch(a) < 0 && in->tdown && pads(a) < DSFL_CHANNELS) {
        act_set_view(a, VIEW_RACK);
        rack_open_add(a);
        return;
    }
    if (pad < 0 || pad >= pads(a)) return;
    int py = (y - GRID_Y) % PAD_H;
    int vel = 127 - py * 60 / PAD_H;
    a->padHeld = pad;
    hit(a, pad, vel);
}

void pads_keys(App *a, Input *in)
{
    if (a->padMode == 1) {
        for (int i = 0; i < 8; i++)
            if (in->down & k_keyPad[i]) {
                chord_off(a);
                a->padKey = i;
                chord_on(a, i, 110);
                a->dirtyBot = 1;
                a->dirtyTop = 1;
            }
        if (a->padKey >= 0 && !(in->held & k_keyPad[a->padKey])) {
            a->padKey = -1;
            if (!in->touching) chord_off(a);
        }
        return;
    }
    if (a->padMode == 2) return;
    for (int i = 0; i < 8; i++)
        if (in->down & k_keyPad[i]) {
            a->padKey = i;
            hit(a, i, 110);
        }
    if (a->padKey >= 0 && !(in->held & k_keyPad[a->padKey])) {
        a->padDirty |= (uint16_t)(1u << (a->padKey & 15));
        a->padKey = -1;
        if (a->padHeld < 0) release(a);
    }
    int rt = slicer_ch(a) >= 0 ? 0 : k_rateTicks[a->padRepeat];
    int held = a->padHeld >= 0 ? a->padHeld : a->padKey;
    if (rt && held >= 0 && a->tr.playing && a->padRec) {
        uint32_t slot = (a->tr.abs - 1) / (uint32_t)rt;
        if (slot != a->padSlot) {
            if (a->padSlot != 0xFFFFFFFFu) record_hit(a, held, 100, slot * (uint32_t)rt + 1, 1);
            a->padSlot = slot;
        }
    }
}
