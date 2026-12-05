#include "ui.h"
#include "assets.h"
#include "values.h"
#include "presets.h"
#include "sinetab.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

SyrBands g_syrDirty[2];

#define C_BG HEXC(0x23272C)
#define C_PANEL HEXC(0x3A4047)
#define C_TITLE_T HEXC(0x31363C)
#define C_TITLE_B HEXC(0x2A2E33)
#define C_EDGE HEXC(0x16191C)
#define C_HI HEXC(0x4A5159)
#define C_DISP HEXC(0x1A1F24)
#define C_DISP_EDGE HEXC(0x111417)
#define C_GRID HEXC(0x262D34)
#define C_TEXT HEXC(0xDDE3E8)
#define C_DIM HEXC(0x6E7882)
#define C_ACC HEXC(0x4AA8F0)
#define C_ACC_LT HEXC(0x7CC3FA)
#define C_ACC_DK HEXC(0x1C4F78)
#define C_ACC_FILL HEXC(0x234B6E)
#define C_GREEN HEXC(0xB4F58C)
#define C_BTN HEXC(0x2E3338)
#define C_BTN_HI HEXC(0x3E444C)
#define C_DECK HEXC(0x353A41)
#define C_KNOB_LT HEXC(0x5A616A)
#define C_KNOB_DK HEXC(0x2B2F35)
#define C_TRACK HEXC(0x1D2125)
#define C_WKEY_T HEXC(0xECEFF2)
#define C_WKEY_B HEXC(0xC3CAD1)
#define C_BKEY_T HEXC(0x2C3137)
#define C_BKEY_B HEXC(0x101215)
#define C_RED HEXC(0xE5534B)
#define C_YEL HEXC(0xE8C547)
#define C_METER HEXC(0x6FD34E)
#define C_TAB HEXC(0x2A2E33)
#define C_TAB_ON HEXC(0x474E56)

// The editor (g_bot) is laid out for g_bot's width: the bottom screen's, or the top screen's while
// the X screen swap shows it there (3DS). The overview is always BW x GH, in a centred window of
// the top surface, so on the swap it fits the bottom screen with touch 1:1. All DS-sized on a DS.
#define SX(v) ((v) * g_bot.w / 256)
#define SXC(v) ((v) * BW / 256)
#define SY(v) ((v) * GH / 192)
#define COL_X ((g_bot.w - COL_W) / 2)
#define COL_W (NWHITE * WKEY_W)
#define TCOL_W (NWHITE * SXC(16)) // overview column
#define TCOL_X ((BW - TCOL_W) / 2)

#define TAB_Y SY(4)
#define ROW_H SY(14)
#define ROWA_Y SY(22)
#define ROWA_H SY(15)
#define KR1_Y SY(41)
#define KR_H SY(47)
#define KR2_Y (KR1_Y + KR_H)
#define KEYS_Y SY(140)
#define KEYS_H SY(48)
#define SIDE_W SX(16)
#define GAP 4
#define CANVAS_Y SY(41)
#define CANVAS_H SY(77)
#define SHAPE_Y SY(122)
#define NWHITE 15
#define WKEY_W SX(16)
#define BKEY_W SX(10)
#define BKEY_H SY(30)
#define PAD_H SY(22)
#define PAD_GAP 4

#define HDR_H SY(18)
#define LOGO_W SXC(64)
#define PRESET_X SXC(76)
#define PRESET_W SXC(104)
#define PRESET_Y ((HDR_H - 1 - PRESET_H) / 2)
#define PRESET_H 15
#define PAN_W ((TCOL_W - GAP) / 2)
#define PAN_X0 TCOL_X
#define PAN_X1 (PAN_X0 + PAN_W + GAP)
#define UP_Y (HDR_H + 4)
#define UP_H SY(96)
#define LO_Y (UP_Y + UP_H + 4)
#define LO_H (GH - LO_Y - 4)
#define PT_H 13
#define NAME_Y 15
#define NAME_H 15
#define NB_LBL_Y 31
#define NB_Y 39
#define NB_H 12
#define WT_Y 53
#define WT_H (UP_H - WT_Y - 2)

enum { PG_OSCA, PG_OSCB, PG_FILTER, PG_MOD, PG_FX, PG_GLOBAL, NPAGES };
static const char *const k_tabs[NPAGES] = { "OSC A", "OSC B", "FILTER", "MOD", "FX", "GLOBAL" };

enum { W_TAB, W_TOGGLE, W_SEL, W_BTN, W_SEG, W_KNOB, W_GRAPH, W_CANVAS, W_KEYS, W_PADS, W_SHAPE };
enum { A_DRAW, A_DONE, A_COPY, A_HOLD, A_CHORDS, A_SAVE, A_CTYPE, A_STRUM };
enum { S_FRAME = 1000, S_KEY, S_SCALE };
enum { SEG_MOD, SEG_FX };
enum { IC_NONE, IC_LED, IC_PENCIL, IC_KEYS, IC_BACK, IC_COPY };

typedef struct {
    int16_t x, y, w, h;
    uint8_t type;
    int16_t id, arg;
} W;

static int s_page, s_mod, s_fx, s_draw, s_frame, s_chords, s_hold, s_oct = 3, s_key, s_scale = 1, s_ctype, s_strum;
static int s_preset;
static char s_name[20];
static SyrPatch s_user[8];
static int s_userOk[8];
static char s_toast[28];
static int s_toastT, s_frameNo;
static int s_tw = -1, s_dragY, s_dragV, s_lastTapT = -100, s_lastTapW = -1;
static int s_keyNote = -1, s_pad = -1, s_padN, s_padNotes[6];
static int s_drawIdx = -1, s_drawVal, s_preview = -1, s_drawDirty, s_canvasDirty;
static int s_strumQ[6], s_strumN, s_strumNext, s_strumVel, s_aChord;
static int s_botFull = 1, s_knobDirty = -1, s_swap, s_botLazy, s_topDragX, s_topDragY, s_topV0, s_topV1, s_rr;
static uint32_t s_keySig, s_graphSig, s_topPs[5], s_topAs[5];

#define PT (syrum_patch()->p)

// The editor's width follows the screen it is shown on (3DS): lay it out again when that changes.
static void set_swap(int on)
{
    int w0 = g_bot.w;
    s_swap = on;
    syrum_host_swap(on);
    if (g_bot.w != w0) s_botFull = 1;
}

static void mark(int scr, int y, int h)
{
    SyrBands *b = &g_syrDirty[scr];
    int y0 = y < 0 ? 0 : y, y1 = y + h > GH ? GH : y + h;
    if (y1 <= y0) return;
    for (int i = 0; i < b->n; i++)
        if (y0 <= b->y1[i] && b->y0[i] <= y1) {
            if (y0 < b->y0[i]) b->y0[i] = (int16_t)y0;
            if (y1 > b->y1[i]) b->y1[i] = (int16_t)y1;
            return;
        }
    if (b->n < 8) {
        b->y0[b->n] = (int16_t)y0;
        b->y1[b->n] = (int16_t)y1;
        b->n++;
    } else {
        b->n = 1;
        b->y0[0] = 0;
        b->y1[0] = GH;
    }
}

static uint32_t hsh(const int *v, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) {
        h ^= (uint32_t)v[i];
        h *= 16777619u;
    }
    return h;
}

static uint32_t patch_sig(int from, int to)
{
    uint32_t h = 2166136261u;
    for (int i = from; i <= to; i++) {
        h ^= (uint8_t)PT[i];
        h *= 16777619u;
    }
    return h;
}

static int cap_top(const FFont *f) { return f->g['H' - 32].y; }
static int cap_h(const FFont *f) { return f->g['H' - 32].h; }
static int text_y(const FFont *f, int y, int h) { return y + (h - cap_h(f)) / 2 - cap_top(f); }

#ifdef DSFL_SIM
int g_textBad;
static void text_check(const FFont *f, int x, int y, int w, int h, int pen_y, const char *t, int l, int r, int pen_x)
{
    int top = 99, bot = -99;
    for (const char *c = t; *c; c++) {
        const FGlyph *g = &f->g[(unsigned char)*c - 32];
        if (!g->h) continue;
        if (g->y < top) top = g->y;
        if (g->y + g->h > bot) bot = g->y + g->h;
    }
    if (top > bot) return;
    int in = h >= 11 ? 2 : 0;
    int capT = pen_y + cap_top(f), capB = pen_y + cap_top(f) + cap_h(f);
    int off = (capT - y) - (y + h - capB);
    int xin = w < 900 ? 2 : 0;
    if (pen_y + top < y + in || pen_y + bot > y + h - in || pen_x + l < x + xin || pen_x + r > x + w - xin || off) {
        g_textBad++;
        printf("%s: \"%s\" box %d,%d %dx%d ink rows %d..%d cols %d..%d\n", off ? "off centre" : "touches/outside box", t, x, y, w, h,
                pen_y + top, pen_y + bot - 1, pen_x + l, pen_x + r - 1);
    }
}
#define TEXT_CHECK(f, x, y, w, h, py, t, l, r, px) text_check(f, x, y, w, h, py, t, l, r, px)
#else
#define TEXT_CHECK(f, x, y, w, h, py, t, l, r, px)
#endif
static int ink_w(const FFont *f, const char *t)
{
    int l, r;
    gfx_text_ink(f, t, &l, &r);
    return r - l;
}

static void text_box(Surf *s, const FFont *f, int x, int y, int w, int h, const char *t, Col c)
{
    int l, r;
    gfx_text_ink(f, t, &l, &r);
    int px = x + (w - (r - l)) / 2 - l, py = text_y(f, y, h);
    TEXT_CHECK(f, x, y, w, h, py, t, l, r, px);
    gfx_text(s, f, px, py, t, c);
}
static void text_left(Surf *s, const FFont *f, int x, int y, int h, const char *t, Col c)
{
    int l, r;
    gfx_text_ink(f, t, &l, &r);
    TEXT_CHECK(f, x, y, 999, h, text_y(f, y, h), t, l, r, x - l);
    gfx_text(s, f, x - l, text_y(f, y, h), t, c);
}
static void text_right(Surf *s, const FFont *f, int xr, int y, int h, const char *t, Col c)
{
    int l, r;
    gfx_text_ink(f, t, &l, &r);
    TEXT_CHECK(f, -1000, y, xr + 1000, h, text_y(f, y, h), t, l, r, xr - r);
    gfx_text(s, f, xr - r, text_y(f, y, h), t, c);
}

static void display_box(Surf *s, int x, int y, int w, int h)
{
    gfx_fill(s, x, y, w, h, C_DISP_EDGE);
    gfx_fill(s, x + 1, y + 1, w - 2, h - 2, C_DISP);
}

static void led_sz(Surf *s, int x, int y, int on, int sz)
{
    gfx_fill(s, x, y, sz, sz, C_EDGE);
    gfx_fill(s, x + 1, y + 1, sz - 2, sz - 2, on ? C_ACC : HEXC(0x41474F));
    if (on) gfx_fill(s, x + 1, y + 1, sz - 4, 1, C_ACC_LT);
}
static void led(Surf *s, int x, int y, int on) { led_sz(s, x, y, on, 6); }

static void icon(Surf *s, int x, int y, int kind, Col c)
{
    switch (kind) {
    case IC_PENCIL:
        for (int i = 0; i < 5; i++) gfx_fill(s, x + 1 + i, y + 5 - i, 2, 1, c);
        gfx_fill(s, x, y + 6, 2, 1, c);
        gfx_fill(s, x + 6, y, 1, 1, c);
        break;
    case IC_KEYS:
        gfx_rect(s, x, y + 1, 7, 5, c);
        gfx_fill(s, x + 2, y + 1, 1, 3, c);
        gfx_fill(s, x + 4, y + 1, 1, 3, c);
        break;
    case IC_BACK:
        for (int i = 0; i < 4; i++) gfx_fill(s, x + 4 - i, y + i, 2, 1, c);
        for (int i = 0; i < 3; i++) gfx_fill(s, x + 2 + i, y + 4 + i, 2, 1, c);
        break;
    case IC_COPY:
        gfx_rect(s, x, y, 5, 5, c);
        gfx_rect(s, x + 2, y + 2, 5, 5, c);
        break;
    }
}

static void zone(Surf *s, const W *g, int kind, int on)
{
    if (kind == IC_LED) led_sz(s, g->x + (g->w - 7) / 2, g->y + (g->h - 7) / 2, on, 7);
    else icon(s, g->x + (g->w - 7) / 2, g->y + (g->h - 7) / 2, kind, kind == IC_KEYS ? (on ? C_ACC : C_DIM) : C_TEXT);
}

static void button(Surf *s, int x, int y, int w, int h, const char *label, int active, int icon)
{
    int lit = active && icon != IC_LED;
    gfx_fill(s, x, y, w, h, lit ? C_ACC : C_EDGE);
    gfx_fill(s, x + 1, y + 1, w - 2, h - 2, lit ? C_ACC_FILL : C_BTN);
    if (!lit) gfx_hline(s, x + 1, y + 1, w - 2, C_BTN_HI);
    (void)icon;
    text_box(s, SF_LBL, x, y, w, h, label, lit ? HEXC(0xFFFFFF) : C_TEXT);
}

static void arrow(Surf *s, int cx2, int cy2, int dir, Col c)
{
    int x0 = (cx2 - 3) / 2, y0 = (cy2 - 5) / 2;
    for (int i = 0; i < 3; i++) gfx_vline(s, dir ? x0 + 2 - i : x0 + i, y0 + i, 5 - 2 * i, c);
}

static void selector(Surf *s, int x, int y, int w, int h, const char *name)
{
    display_box(s, x, y, w, h);
    arrow(s, 2 * x + 14, 2 * y + h, 1, C_TEXT);
    arrow(s, 2 * (x + w) - 14, 2 * y + h, 0, C_TEXT);
    text_box(s, SF_SMALL, x + 12, y, w - 24, h, name, C_TEXT);
}

static void seg_bar(Surf *s, int x, int y, int w, int h, int n, const char *const *labels, int act, const int *leds)
{
    gfx_fill(s, x, y, w, h, C_EDGE);
    int sw = w / n;
    for (int i = 0; i < n; i++) {
        int sx = x + i * sw, ww = (i == n - 1) ? x + w - sx : sw, on = i == act, fw = ww - 1 - (i == n - 1);
        gfx_fill(s, sx + 1, y + 1, fw, h - 2, on ? C_TAB_ON : C_TAB);
        if (on) gfx_hline(s, sx + 1, y + 1, fw, HEXC(0x5C646E));
        const FFont *f = (h - cap_h(SF_SMALL)) % 2 ? SF_LBL : SF_SMALL;
        int ls = (h - 7) % 2 ? 6 : 7;
        if (leds) {
            int gx = sx + (ww - (ls + 4 + ink_w(f, labels[i]))) / 2;
            led_sz(s, gx, y + (h - ls) / 2, leds[i], ls);
            text_left(s, f, gx + ls + 4, y, h, labels[i], C_TEXT);
        } else text_box(s, f, sx, y, ww, h, labels[i], C_TEXT);
    }
}

static void knob(Surf *s, int x, int y, int t1024, int bip, int disabled)
{
    int va = -384 + t1024 * 768 / 1024;
    Col arc = disabled ? C_DIM : C_ACC;
    for (int j = 0; j < KNOB_S; j++) {
        Col *row = s->px + (y + j) * GW + x;
        for (int i = 0; i < KNOB_S; i++) {
            int k = j * KNOB_S + i, ring = k_knob_ring[k], body = k_knob_body[k] & 31;
            if (!ring && !body) continue;
            int a = ((k_knob_ang[k] + 512) & 1023) - 512;
            Col p = row[i];
            if (ring && a >= -384 && a <= 384) {
                int lit = bip ? (va >= 0 ? (a >= 0 && a <= va) : (a <= 0 && a >= va)) : (a <= va);
                p = gfx_mix(p, lit ? arc : C_TRACK, ring);
            }
            if (body) {
                p = gfx_mix(p, gfx_mix(C_KNOB_DK, C_KNOB_LT, (k_knob_body[k] >> 5) * 2), body);
                int r16 = k_knob_rad[k];
                if (r16 >= 24 && r16 <= 96) {
                    int d = abs(a - va) * r16;
                    if (d < 2600) {
                        int al = (2600 - d) * 16 / 1300;
                        p = gfx_mix(p, HEXC(0xFFFFFF), al > 16 ? 16 : al);
                    }
                }
            }
            row[i] = p;
        }
    }
}

static int knob_disabled(int id)
{
    if (id >= P_A_ON && id < P_F_ON) return !PT[id >= P_B_ON ? P_B_ON : P_A_ON];
    if (id >= P_F_TYPE && id <= P_F_KEY) return !PT[P_F_ON];
    return 0;
}

static void knob_cell(Surf *s, int x, int y, int w, int id)
{
    char val[20];
    const SyrParamInfo *pi = &g_syrParams[id];
    int v = PT[id], dis = knob_disabled(id), range = pi->max - pi->min ? pi->max - pi->min : 1;
    syrum_param_format(id, v, val, sizeof(val));

    text_box(s, SF_SMALL, x, y + 4, w, 9, val, dis ? C_DIM : C_TEXT);
    knob(s, x + (w - KNOB_S) / 2, y + 16, (v - pi->min) * 1024 / range, pi->min < 0, dis);
    text_box(s, SF_LBL, x, y + 36, w, 8, pi->label, dis ? C_DIM : C_TEXT);
}

static const int8_t k_scales[8][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 },
    { 0, 2, 3, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 }, { 0, 2, 4, 5, 7, 9, 10 } };
static const char *const k_scaleNames[8] = { "Major", "Minor", "Harm Minor", "Mel Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian" };
static const char *const k_noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

static int base_note(void) { return 12 + s_oct * 12; }

static int chord_notes(int pad, int *out)
{
    int n = 3 + s_ctype, root = base_note() + s_key, cnt = 0;
    for (int k = 0; k < n; k++) {
        int step = pad + 2 * k;
        out[cnt++] = root + k_scales[s_scale][step % 7] + 12 * (step / 7);
    }
    return cnt;
}

static void chord_name(int pad, char *o, int n)
{
    int nt[5];
    chord_notes(pad, nt);
    int r = nt[0], third = nt[1] - r, fifth = nt[2] - r, sev = s_ctype ? nt[3] - r : 0;
    const char *q;
    if (third == 4 && fifth == 7) q = !sev ? "" : sev == 11 ? "maj7" : "7";
    else if (third == 3 && fifth == 7) q = !sev ? "m" : sev == 11 ? "mM7" : "m7";
    else if (third == 3 && fifth == 6) q = !sev ? "dim" : sev == 10 ? "m7b5" : "dim7";
    else if (third == 4 && fifth == 8) q = !sev ? "aug" : "aug7";
    else q = "";
    char qq[12];
    snprintf(qq, sizeof(qq), "%s", q);
    if (s_ctype == 2) {
        char *p = strchr(qq, '7');
        if (p) *p = '9';
        else snprintf(qq, sizeof(qq), "%sadd9", q);
    }
    snprintf(o, n, "%s%s", k_noteNames[r % 12], qq);
}

static int add(W *w, int n, int x, int y, int ww, int h, int type, int id, int arg)
{
    w[n].x = (int16_t)x;
    w[n].y = (int16_t)y;
    w[n].w = (int16_t)ww;
    w[n].h = (int16_t)h;
    w[n].type = (uint8_t)type;
    w[n].id = (int16_t)id;
    w[n].arg = (int16_t)arg;
    return n + 1;
}

static int knob_row(W *w, int n, int y, const int *ids, int cnt)
{
    int cw = COL_W / cnt;
    for (int i = 0; i < cnt; i++) n = add(w, n, COL_X + i * cw, y, cw, KR_H, W_KNOB, ids[i], 0);
    return n;
}

static int build(W *w)
{
    int n = 0;
    for (int i = 0; i < NPAGES; i++) n = add(w, n, COL_X + i * (COL_W / NPAGES), TAB_Y, COL_W / NPAGES, ROW_H, W_TAB, i, 0);
    int selX = COL_X + SIDE_W, selW = COL_W - 2 * SIDE_W, rightX = COL_X + COL_W - SIDE_W;
    switch (s_page) {
    case PG_OSCA:
    case PG_OSCB: {
        int b = (s_page == PG_OSCB) * OSC_STRIDE;
        if (s_draw) {
            n = add(w, n, selX, ROWA_Y, selW, ROWA_H, W_SEL, S_FRAME, 0);
            n = add(w, n, COL_X, ROWA_Y, SIDE_W, ROWA_H, W_BTN, A_DONE, 0);
            n = add(w, n, rightX, ROWA_Y, SIDE_W, ROWA_H, W_BTN, A_COPY, 0);
            n = add(w, n, COL_X, CANVAS_Y, COL_W, CANVAS_H, W_CANVAS, 0, 0);
            for (int i = 0; i < 6; i++) n = add(w, n, COL_X + i * (COL_W / 6), SHAPE_Y, COL_W / 6, ROW_H, W_SHAPE, i, 0);
        } else {
            n = add(w, n, selX, ROWA_Y, selW, ROWA_H, W_SEL, P_A_TBL + b, 0);
            n = add(w, n, COL_X, ROWA_Y, SIDE_W, ROWA_H, W_TOGGLE, P_A_ON + b, 0);
            n = add(w, n, rightX, ROWA_Y, SIDE_W, ROWA_H, W_BTN, A_DRAW, 0);
            int r1[5] = { P_A_WT + b, P_A_UNI + b, P_A_DET + b, P_A_BLEND + b, P_A_LVL + b };
            int r2[5] = { P_A_OCT + b, P_A_SEMI + b, P_A_FINE + b, P_A_PAN + b, P_A_PHASE + b };
            n = knob_row(w, n, KR1_Y, r1, 5);
            n = knob_row(w, n, KR2_Y, r2, 5);
        }
        break;
    }
    case PG_FILTER: {
        n = add(w, n, selX, ROWA_Y, selW, ROWA_H, W_SEL, P_F_TYPE, 0);
        n = add(w, n, COL_X, ROWA_Y, SIDE_W, ROWA_H, W_TOGGLE, P_F_ON, 0);
        n = add(w, n, rightX, ROWA_Y, SIDE_W, ROWA_H, W_TOGGLE, P_F_KEY, 0);
        int r1[5] = { P_F_CUT, P_F_RES, P_F_DRIVE, P_F_FAT, P_F_MIX };
        int r2[5] = { P_E2_A, P_E2_D, P_E2_S, P_E2_R, P_E2_AMT };
        n = knob_row(w, n, KR1_Y, r1, 5);
        n = knob_row(w, n, KR2_Y, r2, 5);
        break;
    }
    case PG_MOD: {
        for (int i = 0; i < 4; i++) n = add(w, n, COL_X + i * (COL_W / 4), ROWA_Y, COL_W / 4, ROWA_H, W_SEG, SEG_MOD, i);
        if (s_mod == 0) {
            int r[5] = { P_E1_A, P_E1_H, P_E1_D, P_E1_S, P_E1_R };
            n = knob_row(w, n, KR1_Y, r, 5);
        } else if (s_mod == 1) {
            int r[5] = { P_E2_A, P_E2_D, P_E2_S, P_E2_R, P_E2_AMT };
            n = knob_row(w, n, KR1_Y, r, 5);
        } else {
            int b = (s_mod - 2) * LFO_STRIDE;
            int r[5] = { P_L1_SHAPE + b, P_L1_RATE + b, P_L1_DEPTH + b, P_L1_DEST + b, P_L1_RISE + b };
            n = knob_row(w, n, KR1_Y, r, 5);
        }
        n = add(w, n, COL_X, KR2_Y, COL_W, KR_H + 1, W_GRAPH, 0, 0);
        break;
    }
    case PG_FX: {
        for (int i = 0; i < 3; i++) n = add(w, n, COL_X + i * (COL_W / 3), ROWA_Y, COL_W / 3, ROWA_H, W_SEG, SEG_FX, i);
        if (s_fx == 0) {
            int r[4] = { P_D_MODE, P_D_DRIVE, P_D_TONE, P_D_MIX };
            n = knob_row(w, n, KR1_Y, r, 4);
        } else if (s_fx == 1) {
            int r[4] = { P_DL_TIME, P_DL_FDBK, P_DL_TONE, P_DL_MIX };
            n = knob_row(w, n, KR1_Y, r, 4);
        } else {
            int r[4] = { P_RV_SIZE, P_RV_DAMP, P_RV_WIDTH, P_RV_MIX };
            n = knob_row(w, n, KR1_Y, r, 4);
        }
        n = add(w, n, COL_X, KR2_Y, COL_W, KR_H + 1, W_GRAPH, 1, 0);
        break;
    }
    case PG_GLOBAL: {
        int hw = (COL_W - GAP) / 2;
        n = add(w, n, COL_X, ROWA_Y, hw, ROWA_H, W_SEL, S_KEY, 0);
        n = add(w, n, COL_X + hw + GAP, ROWA_Y, hw, ROWA_H, W_SEL, S_SCALE, 0);
        int r1[4] = { P_POLY, P_GLIDE, P_VELO, P_MASTER };
        n = knob_row(w, n, KR1_Y, r1, 4);
        int bw = (COL_W - 3 * GAP) / 4, bh = SY(20), y2 = KR2_Y + SY(5), y3 = KR2_Y + KR_H + 1 - bh;
        int a1[4] = { A_HOLD, A_CHORDS, A_STRUM, A_SAVE };
        for (int i = 0; i < 4; i++) n = add(w, n, COL_X + i * (bw + GAP), y2, bw, bh, W_BTN, a1[i], 0);
        for (int i = 0; i < 3; i++) n = add(w, n, COL_X + i * (bw + GAP), y3, bw, bh, W_BTN, A_CTYPE, i);
        n = add(w, n, COL_X + 3 * (bw + GAP), y3, bw, bh, W_TOGGLE, P_LEGATO, 0);
        break;
    }
    }
    n = add(w, n, COL_X, KEYS_Y, COL_W, KEYS_H, s_chords ? W_PADS : W_KEYS, 0, 0);
    return n;
}

static int16_t s_exp45[65];
static int s_meterThr[12];

static void plot(Surf *s, int x0, const int *y16, int n, Col c, int a16, int fillBase, int fillA)
{
    for (int i = 0; i < n; i++) {
        int y = y16[i], ya = i ? (y16[i - 1] + y) / 2 : y, yb = i < n - 1 ? (y + y16[i + 1]) / 2 : y;
        int lo = y, hi = y;
        if (ya < lo) lo = ya;
        if (yb < lo) lo = yb;
        if (ya > hi) hi = ya;
        if (yb > hi) hi = yb;
        lo -= 8;
        hi += 8;
        if (fillA && fillBase * 16 > hi) {
            int fy = (hi + 15) >> 4;
            gfx_blend(s, x0 + i, fy, 1, fillBase - fy, c, fillA);
        } else if (fillA && fillBase * 16 < lo) {
            int fy = lo >> 4;
            gfx_blend(s, x0 + i, fillBase, 1, fy - fillBase, c, fillA);
        }
        for (int py = lo >> 4; py <= hi >> 4; py++) {
            int top = py * 16 > lo ? py * 16 : lo, bot = (py + 1) * 16 < hi ? (py + 1) * 16 : hi;
            if (bot > top) gfx_pixel_blend(s, x0 + i, py, c, (bot - top) * a16 / 16);
        }
    }
}

static void dot(Surf *s, int x, int y, Col c)
{
    gfx_disc(s, x, y, 3, C_DISP);
    gfx_disc(s, x, y, 2, c);
}

static void grid(Surf *s, int x, int y, int w, int h)
{
    for (int i = 1; i < 8; i++) gfx_vline(s, x + i * w / 8, y + 1, h - 2, C_GRID);
    gfx_hline(s, x + 1, y + h / 2, w - 2, C_GRID);
}

static int exp45(int num, int den)
{
    if (den <= 0) return 0;
    int t = num * 64 / den;
    return s_exp45[t > 64 ? 64 : t];
}

static void env_shape(int which, int w, int *lvl, int *segX)
{
    int a = PT[which ? P_E2_A : P_E1_A], h = which ? 0 : PT[P_E1_H], d = PT[which ? P_E2_D : P_E1_D];
    int sus = PT[which ? P_E2_S : P_E1_S], r = PT[which ? P_E2_R : P_E1_R];
    int seg[5] = { 6 + a / 3, h ? 4 + h / 4 : 0, 8 + d / 3, 22, 8 + r / 3 }, tot = 0, x = 0;
    for (int i = 0; i < 5; i++) tot += seg[i];
    for (int i = 0; i < 5; i++) {
        seg[i] = seg[i] * w / tot;
        segX[i] = x;
        x += seg[i];
    }
    segX[5] = w;
    int S = sus * 4096 / 127;
    for (int i = 0; i < w; i++) {
        int v;
        if (i < segX[1]) v = seg[0] ? (i - segX[0]) * 4096 / seg[0] : 4096;
        else if (i < segX[2]) v = 4096;
        else if (i < segX[3]) v = S + (4096 - S) * exp45(i - segX[2], seg[2]) / 4096;
        else if (i < segX[4]) v = S;
        else {
            int rw = w - segX[4], k = i - segX[4];
            v = S * exp45(k, rw) / 4096 * (rw - k) / (rw ? rw : 1);
        }
        lvl[i] = v;
    }
}

static void env_graph(Surf *s, int x, int y, int w, int h, int which)
{
    int lvl[TW], seg[6], y16[TW], gw = w - 8, gx = x + 4, top = y + 5, bh = h - 9;
    grid(s, x, y, w, h);
    env_shape(which, gw, lvl, seg);
    for (int i = 0; i < gw; i++) y16[i] = (top + bh) * 16 - lvl[i] * bh * 16 / 4096;
    plot(s, gx, y16, gw, C_ACC_LT, 16, top + bh, 6);
    for (int i = 1; i < 5; i++) {
        int hx = seg[i] < gw ? seg[i] : gw - 1;
        if (i == 2 && seg[1] == seg[2]) continue;
        int hy = (y16[hx > 0 ? hx - 1 : 0] + 8) >> 4;
        gfx_disc(s, gx + hx, hy, 2, C_TEXT);
        gfx_disc(s, gx + hx, hy, 1, C_DISP);
    }
    int st, lv = syrum_env_view(which, &st);
    if (st < 5) {
        int dx;
        if (st == 0) dx = seg[0] + (seg[1] - seg[0]) * lv / 4096;
        else if (st == 1) dx = (seg[1] + seg[2]) / 2;
        else if (st == 2) {
            dx = seg[2];
            while (dx < seg[3] - 1 && lvl[dx] > lv) dx++;
        } else if (st == 3) dx = (seg[3] + seg[4]) / 2;
        else {
            dx = seg[4];
            while (dx < gw - 1 && lvl[dx] > lv) dx++;
        }
        dot(s, gx + dx, top + bh - lv * bh / 4096, C_TEXT);
    }
}

static int lfo_at(int shape, uint32_t ph)
{
    switch (shape) {
    case LS_SINE: return g_sine256[ph >> 24];
    case LS_TRI: {
        int t = (int)(ph >> 15);
        return t < 65536 ? t - 32768 : 98303 - t;
    }
    case LS_SAW: return 32767 - (int)(ph >> 16);
    case LS_SQUARE: return ph < 0x80000000u ? 32767 : -32767;
    case LS_RAMP: return (int)(ph >> 16) - 32768;
    default: {
        static const int16_t k[8] = { 12000, -20000, 26000, -6000, 3000, -28000, 18000, -12000 };
        return k[ph >> 29];
    }
    }
}

static void lfo_graph(Surf *s, int x, int y, int w, int h, int i)
{
    int b = i * LFO_STRIDE, y16[TW], gw = w - 8, gx = x + 4, mid = y + h / 2, amp = (h - 10) / 2, sh = PT[P_L1_SHAPE + b];
    grid(s, x, y, w, h);
    for (int k = 0; k < gw; k++) y16[k] = mid * 16 - lfo_at(sh, (uint32_t)((uint64_t)k * 0xFFFFFFFFu / (gw - 1))) * amp * 16 / 32768;
    plot(s, gx, y16, gw, C_ACC_LT, 16, mid, 6);
    uint32_t ph = syrum_lfo_phase(i);
    dot(s, gx + (int)((uint64_t)ph * (gw - 1) >> 32), mid - lfo_at(sh, ph) * amp / 32768, C_TEXT);
}

static int filter_cut_shown(void)
{
    if (!PT[P_F_ON]) return 1919;
    return syrum_voices() ? syrum_cutoff_view() : PT[P_F_CUT] * 1920 / 127;
}

static void filter_graph(Surf *s, int x, int y, int w, int h)
{
    int y16[TW], gw = w - 8, gx = x + 4, top = y + 4, bh = h - 8, zero = top + bh * 18 / 48;
    const int16_t *fr = k_fresp[PT[P_F_TYPE]][PT[P_F_RES] >> 3];
    int cut16 = filter_cut_shown() / 12;
    grid(s, x, y, w, h);
    for (int i = 0; i < gw; i++) {
        int d = i * 160 / (gw - 1) - cut16 + 160;
        y16[i] = zero * 16 - (PT[P_F_ON] ? fr[d < 0 ? 0 : d > 320 ? 320 : d] : 0) * bh * 2 / 48;
    }
    plot(s, gx, y16, gw, PT[P_F_ON] ? C_ACC_LT : C_DIM, 16, top + bh, 6);
}

static int tanh_q15(int v)
{
    int a = v < 0 ? -v : v, i = a >> 2, r = i >= 256 ? 32767 : k_tanh4[i] + ((k_tanh4[i + 1] - k_tanh4[i]) * (a & 3) >> 2);
    return v < 0 ? -r : r;
}

static void fx_graph(Surf *s, int x, int y, int w, int h, int which)
{
    int gw = w - 8, gx = x + 4, top = y + 4, bh = h - 8, y16[TW];
    int mix = PT[which == 0 ? P_D_MIX : which == 1 ? P_DL_MIX : P_RV_MIX];
    Col c = mix ? C_ACC_LT : C_DIM;
    grid(s, x, y, w, h);
    if (which == 0) {
        int mid = top + bh / 2, drive = PT[P_D_DRIVE], mode = PT[P_D_MODE], gq = 256 + drive * drive * 3 / 5;
        int bits = 15 - drive / 11, step = 32768 >> bits;
        if (step < 1) step = 1;
        for (int i = 0; i < gw; i++) {
            int xv = 512 * i / (gw - 1) - 256, v = xv * gq >> 8, o;
            if (mode == DM_HARD) o = (v > 205 ? 205 : v < -205 ? -205 : v) * 128;
            else if (mode == DM_FOLD) o = g_sine256[((v * 64) >> 8) & 255] * 7 / 8;
            else if (mode == DM_CRUSH) {
                int q = xv * 128 / (step * 8 > 1 ? step * 8 : 1);
                o = q * step * 8 * 256 / 256;
                if (o > 32767) o = 32767;
                if (o < -32767) o = -32767;
            } else o = tanh_q15(v) * 7 / 8;
            y16[i] = mid * 16 - o * (bh / 2 - 1) * 16 / 32768;
        }
        plot(s, gx, y16, gw, c, 16, mid, 5);
    } else if (which == 1) {
        int ms = k_dly_ms[PT[P_DL_TIME]], fb = PT[P_DL_FDBK] * 30147 / 127, amp = 32768;
        for (int k = 0; k < 24; k++) {
            int px = ms * (k + 1) * gw / 2000, hh = amp * (bh - 2) >> 15;
            if (px >= gw || hh < 1) break;
            gfx_fill(s, gx + px, top + bh - hh, 3, hh, (k & 1) ? C_ACC_DK : c);
            amp = amp * fb >> 15;
        }
    } else {
        int size = PT[P_RV_SIZE], damp = PT[P_RV_DAMP], decay = 48 + 288 * size * size / (127 * 127);
        for (int i = 0; i < gw; i++) {
            int t1024 = i * 1024 / gw, xe = decay * t1024 / 1024;
            int e = xe >= 256 ? 0 : k_expn[xe];
            if (t1024 < 51) e = e * t1024 / 51;
            int hgt = (int)((int64_t)e * (bh - 2) * (1024 - 307 * damp / 127 * t1024 / 1024) >> 26);
            y16[i] = (top + bh) * 16 - hgt * 16;
        }
        plot(s, gx, y16, gw, c, 16, top + bh, 6);
    }
}

enum { WT_NW = SXC(76), WT_AMP = SY(8), WT_DX = 4, WT_DY = 3, WT_W = PAN_W - 6 };

static Col (*s_wtCache)[SYR_FRAMES][WT_W * WT_H];
static uint32_t s_wtKey[2][SYR_FRAMES];
static uint32_t s_wtValid[2];

static void wt_stack(Surf *s, int x, int y, int osc, int on, int near)
{
    int16_t v[WT_NW];
    int y16[WT_NW];
    int ox = x + (WT_W - (WT_NW + WT_DX * (SYR_FRAMES - 1))) / 2, base = y + (WT_H + 2 * WT_AMP + WT_DY * (SYR_FRAMES - 1)) / 2 - WT_AMP;
    display_box(s, x, y, WT_W, WT_H);
    for (int f = SYR_FRAMES - 1; f >= 0; f--) {
        int fx = ox + f * WT_DX, fy = base - f * WT_DY, bot = fy + WT_AMP + 1, d = 16 - f * 12 / (SYR_FRAMES - 1);
        syrum_frame_view(osc, f, v, WT_NW);
        for (int i = 0; i < WT_NW; i++) y16[i] = fy * 16 - v[i] * WT_AMP * 16 / 30000;
        Col fill = on ? gfx_mix(HEXC(0x112A14), HEXC(0x23562A), d) : gfx_mix(HEXC(0x22262B), HEXC(0x30353B), d);
        Col line = on ? gfx_mix(HEXC(0x2E6B2C), HEXC(0x5FB847), d) : gfx_mix(HEXC(0x3A4047), HEXC(0x59616A), d);
        if (f == near && on) {
            fill = HEXC(0x3E8C34);
            line = HEXC(0x8FE56A);
        }
        for (int i = 0; i < WT_NW; i++) {
            int t = (y16[i] + 15) >> 4;
            if (bot > t) gfx_vline(s, fx + i, t, bot - t, fill);
        }
        plot(s, fx, y16, WT_NW, line, 16, 0, 0);
    }
}

static void wt_view(Surf *s, int x, int y, int osc, int on)
{
    int pos = syrum_wt_pos(osc), near = (pos + 128) >> 8;
    if (near > SYR_FRAMES - 1) near = SYR_FRAMES - 1;
    uint32_t key = syrum_table_version(osc) * 2u + (uint32_t)on;
    if (!s_wtCache) wt_stack(s, x, y, osc, on, near);
    else if (!(s_wtValid[osc] & (1u << near)) || s_wtKey[osc][near] != key) {
        wt_stack(s, x, y, osc, on, near);
        for (int j = 0; j < WT_H; j++) memcpy(&s_wtCache[osc][near][j * WT_W], &s->px[(y + j) * GW + x], WT_W * 2);
        s_wtKey[osc][near] = key;
        s_wtValid[osc] |= 1u << near;
    } else
        for (int j = 0; j < WT_H; j++) memcpy(&s->px[(y + j) * GW + x], &s_wtCache[osc][near][j * WT_W], WT_W * 2);
    int16_t v[WT_NW];
    int y16[WT_NW];
    int ox = x + (WT_W - (WT_NW + WT_DX * (SYR_FRAMES - 1))) / 2, base = y + (WT_H + 2 * WT_AMP + WT_DY * (SYR_FRAMES - 1)) / 2 - WT_AMP;
    int fx16 = ox * 16 + pos * WT_DX * 16 / 256, fy16 = base * 16 - pos * WT_DY * 16 / 256;
    syrum_morph_view(osc, v, WT_NW);
    for (int i = 0; i < WT_NW; i++) y16[i] = fy16 - v[i] * WT_AMP * 16 / 30000;
    plot(s, (fx16 + 8) >> 4, y16, WT_NW, on ? C_GREEN : HEXC(0x9AA3AC), 16, (fy16 + 8) >> 4, on ? 5 : 2);
}

static void panel(Surf *s, int x, int y, int w, int h, const char *title, const char *right, int ledOn)
{
    gfx_fill(s, x, y, w, h, C_EDGE);
    gfx_fill(s, x + 1, y + 1, w - 2, h - 2, C_PANEL);
    gfx_grad(s, x + 1, y + 1, w - 2, PT_H - 1, C_TITLE_T, C_TITLE_B);
    gfx_hline(s, x + 1, y + PT_H, w - 2, C_EDGE);
    int tx = x + 5;
    if (ledOn >= 0) {
        led(s, x + 4, y + 1 + (PT_H - 1 - 6) / 2, ledOn);
        tx = x + 14;
    }
    text_left(s, SF_LBL, tx, y + 1, PT_H - 1, title, C_TEXT);
    if (right) {
        char up[24];
        int i;
        for (i = 0; right[i] && i < 23; i++) up[i] = (right[i] >= 'a' && right[i] <= 'z') ? right[i] - 32 : right[i];
        up[i] = 0;
        text_right(s, SF_LBL, x + w - 5, y + 1, PT_H - 1, up, C_TEXT);
    }
}

static void numbox(Surf *s, int x, int y, int w, int h, const char *l, const char *v)
{
    display_box(s, x, y, w, h);
    if (!l || ink_w(SF_LBL, l) + ink_w(SF_LBL, v) + 9 > w) {
        text_box(s, SF_LBL, x, y, w, h, v, C_ACC_LT);
        return;
    }
    text_left(s, SF_LBL, x + 3, y, h, l, C_TEXT);
    text_right(s, SF_LBL, x + w - 3, y, h, v, C_ACC_LT);
}

static void info_row(Surf *s, int x, int y, int w, int h, const char *l, const char *lv, const char *r, const char *rv)
{
    int bw = (w - 6 - 2) / 2, by = y + h - 2 - 12;
    numbox(s, x + 3, by, bw, 12, l, lv);
    numbox(s, x + w - 3 - bw, by, bw, 12, r, rv);
}

static int meter_len(int v)
{
    int n = 0;
    while (n < 11 && v >= s_meterThr[n]) n++;
    return n;
}

static void draw_meter(Surf *s)
{
    int ml, mr;
    syrum_meter(&ml, &mr);
    int tw = ink_w(SF_SMALL, "MASTER"), bw = 3, mh = 11, total = tw + 5 + 2 * bw + 1;
    int bx = BW - TCOL_X - LOGO_W + (LOGO_W - total) / 2, mx = bx + tw + 5, my = (HDR_H - 1 - mh) / 2;
    for (int ch = 0; ch < 2; ch++) {
        int xx = mx + ch * (bw + 1), len = meter_len(ch ? mr : ml);
        gfx_fill(s, xx, my, bw, mh, C_DISP);
        for (int k = 0; k < len; k++) gfx_hline(s, xx, my + mh - 1 - k, bw, k >= mh - 2 ? C_RED : k >= mh - 4 ? C_YEL : C_METER);
    }
}

static void draw_header(Surf *s)
{
    gfx_grad(&g_top, 0, 0, g_top.w, HDR_H - 1, HEXC(0x2C3137), HEXC(0x21252A)); // full width
    gfx_hline(&g_top, 0, HDR_H - 1, g_top.w, C_EDGE);
    int l, r;
    gfx_text_ink(SF_LOGO, "SYRUM", &l, &r);
    gfx_text(s, SF_LOGO, TCOL_X + (LOGO_W - (r - l)) / 2 - l, (HDR_H - 1 - cap_h(SF_LOGO)) / 2 - cap_top(SF_LOGO), "SYRUM", C_TEXT);
    display_box(s, PRESET_X, PRESET_Y, PRESET_W, PRESET_H);
    arrow(s, 2 * PRESET_X + 12, 2 * PRESET_Y + PRESET_H, 1, C_TEXT);
    arrow(s, 2 * (PRESET_X + PRESET_W) - 12, 2 * PRESET_Y + PRESET_H, 0, C_TEXT);
    if (s_toastT > 0) text_box(s, SF_SMALL, PRESET_X + 10, PRESET_Y, PRESET_W - 20, PRESET_H, s_toast, C_ACC_LT);
    else text_box(s, SF_SMALL, PRESET_X + 10, PRESET_Y, PRESET_W - 20, PRESET_H, s_name, C_TEXT);
    int tw = ink_w(SF_SMALL, "MASTER"), bw = 3, total = tw + 5 + 2 * bw + 1;
    text_left(s, SF_SMALL, BW - TCOL_X - LOGO_W + (LOGO_W - total) / 2, 0, HDR_H - 1, "MASTER", C_TEXT);
    draw_meter(s);
}

static void draw_osc_display(Surf *s, int o)
{
    int x = o ? PAN_X1 : PAN_X0, dy = UP_Y + WT_Y, pos = syrum_wt_pos(o);
    char t[24];
    wt_view(s, x + 3, dy, o, PT[P_A_ON + o * OSC_STRIDE]);
    if (s_draw && s_page == o) snprintf(t, sizeof(t), "DRAW %d", s_frame + 1);
    else snprintf(t, sizeof(t), "%d", pos / 256 + 1);
    text_right(s, SF_LBL, x + PAN_W - 3 - 4, dy + WT_H - 11, 8, t, C_ACC_LT);
}

static void draw_osc(Surf *s, int o)
{
    int x = o ? PAN_X1 : PAN_X0, b = o * OSC_STRIDE, on = PT[P_A_ON + b];
    char v[4][8], t[16];
    panel(s, x, UP_Y, PAN_W, UP_H, o ? "OSC B" : "OSC A", NULL, on);
    selector(s, x + 3, UP_Y + NAME_Y, PAN_W - 6, NAME_H, syrum_table_name(PT[P_A_TBL + b]));
    static const char *const lab[4] = { "OCT", "SEM", "FIN", "UNI" };
    snprintf(v[0], 8, "%d", PT[P_A_OCT + b]);
    snprintf(v[1], 8, "%d", PT[P_A_SEMI + b]);
    snprintf(v[2], 8, "%d", PT[P_A_FINE + b]);
    snprintf(v[3], 8, "%d", PT[P_A_UNI + b]);
    int bw = 26, bx0 = x + 3 + (PAN_W - 6 - (4 * bw + 3 * 2)) / 2;
    for (int i = 0; i < 4; i++) {
        int bx = bx0 + i * (bw + 2);
        text_box(s, SF_LBL, bx, UP_Y + NB_LBL_Y, bw, 8, lab[i], C_TEXT);
        numbox(s, bx, UP_Y + NB_Y, bw, NB_H, NULL, v[i]);
    }
    (void)t;
    draw_osc_display(s, o);
}

static void draw_filter_display(Surf *s)
{
    int dy = LO_Y + PT_H + 2, dh = LO_H - (PT_H + 2) - 2 - 12 - 2;
    display_box(s, PAN_X0 + 3, dy, PAN_W - 6, dh);
    filter_graph(s, PAN_X0 + 3, dy, PAN_W - 6, dh);
}

static void draw_filter(Surf *s)
{
    char b[16], d[16];
    panel(s, PAN_X0, LO_Y, PAN_W, LO_H, "FILTER", syrum_param_list(P_F_TYPE, PT[P_F_TYPE]), PT[P_F_ON]);
    int dy = LO_Y + PT_H + 2, dh = LO_H - (PT_H + 2) - 2 - 12 - 2;
    display_box(s, PAN_X0 + 3, dy, PAN_W - 6, dh);
    filter_graph(s, PAN_X0 + 3, dy, PAN_W - 6, dh);
    syrum_param_format(P_F_CUT, PT[P_F_CUT], b, sizeof(b));
    syrum_param_format(P_F_RES, PT[P_F_RES], d, sizeof(d));
    info_row(s, PAN_X0, LO_Y, PAN_W, LO_H, "CUT", b, "RES", d);
}

static int ctx_kind(int *arg)
{
    *arg = 0;
    if (s_page == PG_FILTER) {
        *arg = 1;
        return 0;
    }
    if (s_page == PG_MOD) {
        if (s_mod < 2) {
            *arg = s_mod;
            return 0;
        }
        *arg = s_mod - 2;
        return 1;
    }
    if (s_page == PG_FX) {
        *arg = s_fx;
        return 2;
    }
    return 0;
}

static void draw_ctx_display(Surf *s)
{
    int arg, kind = ctx_kind(&arg), x = PAN_X1, dy = LO_Y + PT_H + 2, dh = LO_H - (PT_H + 2) - 2 - 12 - 2;
    display_box(s, x + 3, dy, PAN_W - 6, dh);
    if (kind == 0) env_graph(s, x + 3, dy, PAN_W - 6, dh, arg);
    else if (kind == 1) lfo_graph(s, x + 3, dy, PAN_W - 6, dh, arg);
    else fx_graph(s, x + 3, dy, PAN_W - 6, dh, arg);
    if (s_page == PG_GLOBAL) {
        char b[16], d[16];
        int cp = syrum_host_cpu();
        snprintf(b, sizeof(b), "%d", syrum_voices());
        if (cp >= 0) snprintf(d, sizeof(d), "%d%%", cp);
        else snprintf(d, sizeof(d), "-");
        if (syrum_host_drops()) {
            snprintf(b, sizeof(b), "%d", syrum_host_drops());
            info_row(s, x, LO_Y, PAN_W, LO_H, "DROPS", b, "CPU", d);
        } else info_row(s, x, LO_Y, PAN_W, LO_H, "VOICES", b, "CPU", d);
    }
}

static void draw_ctx(Surf *s)
{
    char b[24], d[24], right[24] = "";
    int arg, kind = ctx_kind(&arg), x = PAN_X1;
    static const char *const fn[3] = { "DISTORTION", "DELAY", "REVERB" };
    const char *title = kind == 0 ? (arg ? "ENV 2" : "ENV 1") : kind == 1 ? (arg ? "LFO 2" : "LFO 1") : fn[arg];
    if (kind == 1) snprintf(right, sizeof(right), "%s", syrum_param_list(P_L1_SHAPE, PT[P_L1_SHAPE + arg * LFO_STRIDE]));
    if (kind == 2 && arg == 0) snprintf(right, sizeof(right), "%s", syrum_param_list(P_D_MODE, PT[P_D_MODE]));
    if (kind == 0) snprintf(right, sizeof(right), arg ? "CUTOFF" : "AMP");
    panel(s, x, LO_Y, PAN_W, LO_H, title, right, -1);
    int dy = LO_Y + PT_H + 2, dh = LO_H - (PT_H + 2) - 2 - 12 - 2;
    display_box(s, x + 3, dy, PAN_W - 6, dh);
    if (kind == 0) env_graph(s, x + 3, dy, PAN_W - 6, dh, arg);
    else if (kind == 1) lfo_graph(s, x + 3, dy, PAN_W - 6, dh, arg);
    else fx_graph(s, x + 3, dy, PAN_W - 6, dh, arg);
    const char *la, *lb;
    if (s_page == PG_GLOBAL) {
        int cp = syrum_host_cpu();
        la = "VOICES";
        snprintf(b, sizeof(b), "%d", syrum_voices());
        lb = "CPU";
        if (cp >= 0) snprintf(d, sizeof(d), "%d%%", cp);
        else snprintf(d, sizeof(d), "-");
    } else if (kind == 0) {
        la = "ATK";
        syrum_param_format(arg ? P_E2_A : P_E1_A, PT[arg ? P_E2_A : P_E1_A], b, sizeof(b));
        if (arg) {
            lb = "AMT";
            syrum_param_format(P_E2_AMT, PT[P_E2_AMT], d, sizeof(d));
        } else {
            lb = "REL";
            syrum_param_format(P_E1_R, PT[P_E1_R], d, sizeof(d));
        }
    } else if (kind == 1) {
        int b2 = arg * LFO_STRIDE;
        la = "RATE";
        syrum_param_format(P_L1_RATE + b2, PT[P_L1_RATE + b2], b, sizeof(b));
        lb = "DEST";
        snprintf(d, sizeof(d), "%s", syrum_param_list(P_L1_DEST, PT[P_L1_DEST + b2]));
    } else {
        int mid = arg == 0 ? P_D_MIX : arg == 1 ? P_DL_MIX : P_RV_MIX, pid = arg == 0 ? P_D_DRIVE : arg == 1 ? P_DL_TIME : P_RV_SIZE;
        la = g_syrParams[pid].label;
        syrum_param_format(pid, PT[pid], b, sizeof(b));
        lb = "MIX";
        syrum_param_format(mid, PT[mid], d, sizeof(d));
    }
    info_row(s, x, LO_Y, PAN_W, LO_H, la, b, lb, d);
}

static Surf s_topWin;
static Surf *top_surf(void)
{
    if (g_top.w == BW) return &g_top;
    s_topWin = gfx_sub(&g_top, (g_top.w - BW) / 2, 0, BW, GH);
    return &s_topWin;
}

static void top_update(int force, int anim)
{
    Surf *s = top_surf();
    s_rr = (s_rr + 1) % 5;
    int moved = 0;
    if (force) {
        gfx_fill(&g_top, 0, 0, g_top.w, GH, C_BG);
        mark(0, 0, GH);
    }
    int ml, mr;
    syrum_meter(&ml, &mr);
    int arg, kind = ctx_kind(&arg);
    for (int k = 0; k < 5; k++) {
        int r = (k + s_rr) % 5;
        uint32_t ps, as;
        if (r == 0) {
            int v[] = { s_preset, s_toastT > 0, (int)hsh((const int *)s_toast, 6) };
            int m[] = { meter_len(ml), meter_len(mr) };
            ps = hsh(v, 3);
            as = hsh(m, 2);
        } else if (r <= 2) {
            int o = r - 1;
            int v[] = { (int)patch_sig(P_A_ON + o * OSC_STRIDE, P_A_PHASE + o * OSC_STRIDE), (int)syrum_table_version(o),
                s_draw && s_page == o, s_frame };
            int m[] = { syrum_wt_pos(o) >> 3 };
            ps = hsh(v, 4);
            as = hsh(m, 1);
        } else if (r == 3) {
            int v[] = { (int)patch_sig(P_F_ON, P_F_KEY) };
            int m[] = { filter_cut_shown() >> 4 };
            ps = hsh(v, 1);
            as = hsh(m, 1);
        } else {
            int st = 5, lv = 0;
            if (kind == 0) lv = syrum_env_view(arg, &st) >> 7;
            int v[] = { s_page, kind, arg, (int)patch_sig(P_E1_A, P_RV_MIX) };
            int m[] = { st, lv, kind == 1 ? (int)(syrum_lfo_phase(arg) >> 26) : 0, s_page == PG_GLOBAL ? syrum_voices() : 0,
                s_page == PG_GLOBAL ? syrum_host_cpu() * 100 + syrum_host_drops() : 0 };
            ps = hsh(v, 4);
            as = hsh(m, 5);
        }
        if (!force && ps == s_topPs[r]) {
            if (!anim || as == s_topAs[r] || moved >= 2) continue;
            moved++;
            s_topAs[r] = as;
            if (r == 0) {
                draw_meter(s);
                mark(0, 0, HDR_H);
            } else if (r <= 2) {
                draw_osc_display(s, r - 1);
                mark(0, UP_Y + WT_Y, WT_H);
            } else if (r == 3) {
                draw_filter_display(s);
                mark(0, LO_Y + PT_H + 2, LO_H - PT_H - 18);
            } else {
                draw_ctx_display(s);
                mark(0, LO_Y + PT_H + 2, LO_H - PT_H - 4);
            }
            continue;
        }
        s_topPs[r] = ps;
        s_topAs[r] = as;
        switch (r) {
        case 0: {
            draw_header(s);
            mark(0, 0, HDR_H);
            break;
        }
        case 1:
        case 2: {
            draw_osc(s, r - 1);
            mark(0, UP_Y, UP_H);
            break;
        }
        case 3: {
            draw_filter(s);
            mark(0, LO_Y, LO_H);
            break;
        }
        default: {
            draw_ctx(s);
            mark(0, LO_Y, LO_H);
            break;
        }
        }
    }
}

static int is_black(int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
static int white_note(int i)
{
    static const int8_t k[7] = { 0, 2, 4, 5, 7, 9, 11 };
    return base_note() + (i / 7) * 12 + k[i % 7];
}
static int key_lit(int note) { return note == s_keyNote || syrum_held(note); }

static void draw_keys(Surf *s)
{
    int x0 = COL_X, y0 = KEYS_Y;
    gfx_fill(s, x0, y0, COL_W, KEYS_H, C_EDGE);
    for (int i = 0; i < NWHITE; i++) {
        int note = white_note(i), on = key_lit(note), x = x0 + i * WKEY_W;
        gfx_grad(s, x + 1, y0 + 1, WKEY_W - 1, KEYS_H - 2, on ? HEXC(0x8FCDFB) : C_WKEY_T, on ? HEXC(0x3F95DD) : C_WKEY_B);
        if (note % 12 == 0) {
            char t[12];
            snprintf(t, sizeof(t), "C%d", note / 12 - 1);
            text_box(s, SF_LBL, x + 1, y0 + KEYS_H - 12, WKEY_W - 1, 10, t, on ? HEXC(0xFFFFFF) : HEXC(0x5A626A));
        }
    }
    for (int i = 0; i < NWHITE - 1; i++) {
        int note = white_note(i) + 1;
        if (!is_black(note % 12)) continue;
        int on = key_lit(note), x = x0 + (i + 1) * WKEY_W - BKEY_W / 2 + 1;
        gfx_fill(s, x - 1, y0, BKEY_W + 1, BKEY_H + 1, C_EDGE);
        gfx_grad(s, x, y0 + 1, BKEY_W - 1, BKEY_H - 1, on ? C_ACC_LT : C_BKEY_T, on ? HEXC(0x2A7DC4) : C_BKEY_B);
        gfx_vline(s, x + 1, y0 + 1, BKEY_H - 3, on ? HEXC(0xB5DDFC) : HEXC(0x41474F));
    }
}

static void draw_pads(Surf *s)
{
    int pw = (COL_W - 3 * GAP) / 4;
    gfx_fill(s, COL_X, KEYS_Y, COL_W, KEYS_H, C_BG);
    for (int i = 0; i < 8; i++) {
        int x = COL_X + (i % 4) * (pw + GAP), y = KEYS_Y + (i / 4) * (PAD_H + PAD_GAP), on = i == s_pad;
        char nm[12];
        chord_name(i, nm, sizeof(nm));
        gfx_fill(s, x, y, pw, PAD_H, on ? C_ACC : C_EDGE);
        gfx_fill(s, x + 1, y + 1, pw - 2, PAD_H - 2, on ? C_ACC_FILL : C_DECK);
        if (!on) gfx_hline(s, x + 1, y + 1, pw - 2, C_HI);
        text_box(s, SF_BODY, x, y, pw, PAD_H, nm, on ? HEXC(0xFFFFFF) : C_TEXT);
    }
}

static void draw_canvas(Surf *s)
{
    int osc = s_page == PG_OSCB, x = COL_X, y = CANVAS_Y, w = COL_W, h = CANVAS_H, mid = y + h / 2, amp = h / 2 - 4, y16[TW];
    display_box(s, x, y, w, h);
    grid(s, x, y, w, h);
    int8_t *cur = syrum_patch()->user[osc][s_frame];
    if (s_frame > 0) {
        int8_t *pv = syrum_patch()->user[osc][s_frame - 1];
        for (int i = 0; i < w; i++) y16[i] = mid * 16 - pv[i * SYR_DRAW_N / w] * amp * 16 / 127;
        plot(s, x, y16, w, HEXC(0x2E6B2C), 16, 0, 0);
    }
    for (int i = 0; i < w; i++) {
        int k = i * SYR_DRAW_N / w, fr = (i * SYR_DRAW_N) % w, a = cur[k], b = k == SYR_DRAW_N - 1 ? a : cur[k + 1];
        y16[i] = mid * 16 - (a * 16 + (b - a) * 16 * fr / w) * amp / 127;
    }
    plot(s, x, y16, w, C_GREEN, 16, mid, 5);
}

static const char *btn_label(int id, int arg)
{
    switch (id) {
    case A_DRAW: return "DRAW";
    case A_DONE: return "DONE";
    case A_COPY: return "COPY";
    case A_HOLD: return "HOLD";
    case A_CHORDS: return "CHORDS";
    case A_STRUM: return "STRUM";
    case A_SAVE: return "SAVE";
    case A_CTYPE: return arg == 0 ? "TRIAD" : arg == 1 ? "7TH" : "9TH";
    }
    return "";
}

static int btn_active(int id, int arg)
{
    switch (id) {
    case A_HOLD: return s_hold;
    case A_CHORDS: return s_chords;
    case A_STRUM: return s_strum;
    case A_CTYPE: return arg == s_ctype;
    }
    return 0;
}

static void draw_widget(Surf *s, const W *g)
{
    char tmp[24];
    switch (g->type) {
    case W_TAB:
        if (g->id == 0) seg_bar(s, COL_X, TAB_Y, COL_W, ROW_H, NPAGES, k_tabs, s_page, NULL);
        break;
    case W_TOGGLE:
        if (g->id == P_LEGATO) button(s, g->x, g->y, g->w, g->h, "LEGATO", PT[g->id], IC_NONE);
        else if (g->id == P_F_KEY) zone(s, g, IC_KEYS, PT[g->id]);
        else zone(s, g, IC_LED, PT[g->id]);
        break;
    case W_BTN:
        if (g->id == A_DRAW || g->id == A_DONE || g->id == A_COPY)
            zone(s, g, g->id == A_DRAW ? IC_PENCIL : g->id == A_DONE ? IC_BACK : IC_COPY, 0);
        else button(s, g->x, g->y, g->w, g->h, btn_label(g->id, g->arg), btn_active(g->id, g->arg), IC_NONE);
        break;
    case W_SEL: {
        const char *name;
        if (g->id == S_FRAME) {
            snprintf(tmp, sizeof(tmp), "Frame %d / 8", s_frame + 1);
            name = tmp;
        } else if (g->id == S_KEY) {
            snprintf(tmp, sizeof(tmp), "Key %s", k_noteNames[s_key]);
            name = tmp;
        } else if (g->id == S_SCALE) name = k_scaleNames[s_scale];
        else name = syrum_param_list(g->id, PT[g->id]);
        if (g->w == COL_W - 2 * SIDE_W) {
            display_box(s, COL_X, g->y, COL_W, g->h);
            gfx_vline(s, g->x, g->y + 3, g->h - 6, C_GRID);
            gfx_vline(s, g->x + g->w - 1, g->y + 3, g->h - 6, C_GRID);
            arrow(s, 2 * g->x + 16, 2 * g->y + g->h, 1, C_TEXT);
            arrow(s, 2 * (g->x + g->w) - 16, 2 * g->y + g->h, 0, C_TEXT);
            text_box(s, SF_SMALL, g->x + 14, g->y, g->w - 28, g->h, name, C_TEXT);
        } else selector(s, g->x, g->y, g->w, g->h, name);
        break;
    }
    case W_SEG:
        if (g->arg) break;
        if (g->id == SEG_MOD) {
            static const char *const l[4] = { "ENV 1", "ENV 2", "LFO 1", "LFO 2" };
            seg_bar(s, COL_X, ROWA_Y, COL_W, ROWA_H, 4, l, s_mod, NULL);
        } else {
            static const char *const l[3] = { "DIST", "DELAY", "REVERB" };
            int leds[3] = { PT[P_D_MIX] > 0, PT[P_DL_MIX] > 0, PT[P_RV_MIX] > 0 };
            seg_bar(s, COL_X, ROWA_Y, COL_W, ROWA_H, 3, l, s_fx, leds);
        }
        break;
    case W_KNOB: {
        int x0 = g->x < COL_X + 1 ? COL_X + 1 : g->x, x1 = g->x + g->w > COL_X + COL_W - 1 ? COL_X + COL_W - 1 : g->x + g->w;
        gfx_fill(s, x0, g->y + 1, x1 - x0, g->h - 2, C_DECK);
        knob_cell(s, g->x, g->y, g->w, g->id);
        break;
    }
    case W_GRAPH:
        display_box(s, g->x, g->y, g->w, g->h);
        if (g->id == 0) {
            if (s_mod < 2) env_graph(s, g->x, g->y, g->w, g->h, s_mod);
            else lfo_graph(s, g->x, g->y, g->w, g->h, s_mod - 2);
        } else fx_graph(s, g->x, g->y, g->w, g->h, s_fx);
        break;
    case W_CANVAS: draw_canvas(s); break;
    case W_SHAPE:
        if (g->id == 0) {
            static const char *const l[6] = { "SINE", "SAW", "SQR", "TRI", "SMOOTH", "RAND" };
            seg_bar(s, COL_X, SHAPE_Y, COL_W, ROW_H, 6, l, -1, NULL);
        }
        break;
    case W_KEYS: draw_keys(s); break;
    case W_PADS: draw_pads(s); break;
    }
}

static void bottom_full(const W *w, int n)
{
    Surf *s = &g_bot;
    gfx_fill(s, 0, 0, s->w, GH, C_BG);
    if (!s_draw || (s_page != PG_OSCA && s_page != PG_OSCB)) {
        int two = s_page <= PG_FILTER, hh = two ? 2 * KR_H + 1 : KR_H + 1;
        gfx_fill(s, COL_X, KR1_Y, COL_W, hh, C_EDGE);
        gfx_fill(s, COL_X + 1, KR1_Y + 1, COL_W - 2, hh - 2, C_DECK);
        if (two) gfx_hline(s, COL_X + 1, KR2_Y, COL_W - 2, C_EDGE);
    }
    for (int i = 0; i < n; i++) draw_widget(s, &w[i]);
    mark(1, 0, GH);
}

static const W *find_type(const W *w, int n, int type)
{
    for (int i = 0; i < n; i++)
        if (w[i].type == type) return &w[i];
    return NULL;
}

static void toast(const char *t)
{
    snprintf(s_toast, sizeof(s_toast), "%s", t);
    s_toastT = 90;
}

void syrum_ui_toast(const char *t) { toast(t); }

static void load_preset(int i)
{
    int f = syrum_preset_count();
    SyrPatch p;
    if (i < f) syrum_preset_get(i, &p);
    else p = s_user[i - f];
    syrum_load(&p);
    snprintf(s_name, sizeof(s_name), "%s", p.name);
    s_preset = i;
    s_draw = 0;
}

static void step_preset(int d)
{
    int f = syrum_preset_count(), total = f + 8, i = s_preset;
    for (int k = 0; k < total; k++) {
        i = (i + d + total) % total;
        if (i < f || s_userOk[i - f]) break;
    }
    load_preset(i);
}

static void save_user(void)
{
    int f = syrum_preset_count(), slot = -1;
    if (s_preset >= f) slot = s_preset - f;
    for (int i = 0; i < 8 && slot < 0; i++)
        if (!s_userOk[i]) slot = i;
    if (slot < 0) slot = 0;
    SyrPatch p = *syrum_patch();
    if (s_preset < f) {
        char base[16];
        snprintf(base, sizeof(base), "%.15s", s_name);
        snprintf(p.name, sizeof(p.name), "U%c %.11s", '1' + slot, base);
    }
    s_user[slot] = p;
    s_userOk[slot] = 1;
    s_preset = f + slot;
    snprintf(s_name, sizeof(s_name), "%s", p.name);
    char t[28];
    if (syrum_host_save_user(s_user, 8)) snprintf(t, sizeof(t), "Saved to User %d", slot + 1);
    else snprintf(t, sizeof(t), "No SD card: not saved");
    toast(t);
}

static void set_param(int id, int v)
{
    const SyrParamInfo *pi = &g_syrParams[id];
    if (v < pi->min) v = pi->min;
    if (v > pi->max) v = pi->max;
    if (PT[id] == v) return;
    if ((id == P_A_TBL || id == P_B_TBL) && v == SYR_USER_TABLE) {
        int osc = id == P_B_TBL, empty = 1;
        for (int f = 0; f < SYR_FRAMES && empty; f++)
            for (int i = 0; i < SYR_DRAW_N; i++)
                if (syrum_patch()->user[osc][f][i]) {
                    empty = 0;
                    break;
                }
        if (empty) syrum_user_from_table(osc);
    }
    PT[id] = (int8_t)v;
    syrum_changed(id);
}

static void enter_draw(int osc)
{
    int tid = P_A_TBL + osc * OSC_STRIDE;
    if (PT[tid] != SYR_USER_TABLE) {
        syrum_user_from_table(osc);
        PT[tid] = SYR_USER_TABLE;
        syrum_changed(tid);
    }
    PT[P_A_ON + osc * OSC_STRIDE] = 1;
    s_frame = (PT[P_A_WT + osc * OSC_STRIDE] * 7 + 63) / 127;
    s_draw = 1;
}

static void pad_off(void)
{
    for (int i = 0; i < s_padN; i++) syrum_note_off(s_padNotes[i]);
    s_padN = 0;
    s_strumN = 0;
    s_pad = -1;
}

static void pad_on(int pad, int vel)
{
    pad_off();
    s_pad = pad;
    s_padN = chord_notes(pad, s_padNotes);
    if (s_strum) {
        s_strumN = s_padN;
        for (int i = 0; i < s_padN; i++) s_strumQ[i] = s_padNotes[i];
        s_strumNext = 0;
        s_strumVel = vel;
    } else
        for (int i = 0; i < s_padN; i++) syrum_note_on(s_padNotes[i], vel);
}

static void shape_frame(int osc, int shape)
{
    int8_t *w = syrum_patch()->user[osc][s_frame];
    static uint32_t rng = 0x9E3779B9;
    if (shape == 4) {
        int8_t t[SYR_DRAW_N];
        for (int i = 0; i < SYR_DRAW_N; i++)
            t[i] = (int8_t)((w[(i + SYR_DRAW_N - 1) % SYR_DRAW_N] + 2 * w[i] + w[(i + 1) % SYR_DRAW_N]) / 4);
        memcpy(w, t, SYR_DRAW_N);
    } else
        for (int i = 0; i < SYR_DRAW_N; i++) {
            int v;
            switch (shape) {
            case 0: v = g_sine256[i * 2] * 118 / 32767; break;
            case 1: v = 118 - i * 236 / (SYR_DRAW_N - 1); break;
            case 2: v = i < SYR_DRAW_N / 2 ? 100 : -100; break;
            case 3:
                v = i < SYR_DRAW_N / 4       ? i * 472 / SYR_DRAW_N
                    : i < 3 * SYR_DRAW_N / 4 ? 236 - i * 472 / SYR_DRAW_N
                                             : i * 472 / SYR_DRAW_N - 472;
                break;
            default:
                rng = rng * 1664525u + 1013904223u;
                v = (int)((rng >> 24) & 255) - 128;
                break;
            }
            w[i] = (int8_t)(v > 127 ? 127 : v < -127 ? -127 : v);
        }
    syrum_user_edit(osc, s_frame);
    s_canvasDirty = 1;
}

static int hit(const W *g, int x, int y) { return x >= g->x && x < g->x + g->w && y >= g->y && y < g->y + g->h; }

static int key_at(int x, int y, int *vel)
{
    int rx = x - COL_X, ry = y - KEYS_Y;
    if (rx < 0 || rx >= COL_W || ry < 0 || ry >= KEYS_H) return -1;
    *vel = 50 + ry * 77 / (KEYS_H - 1);
    if (ry < BKEY_H)
        for (int i = 0; i < NWHITE - 1; i++) {
            int note = white_note(i) + 1, bx = (i + 1) * WKEY_W - BKEY_W / 2;
            if (is_black(note % 12) && rx >= bx && rx < bx + BKEY_W) return note;
        }
    return white_note(rx / WKEY_W);
}

static void touch_down(const W *w, int n, int x, int y)
{
    for (int i = 0; i < n; i++) {
        const W *g = &w[i];
        if (!hit(g, x, y)) continue;
        s_tw = i;
        switch (g->type) {
        case W_TAB:
            if (s_page != g->id) {
                s_page = g->id;
                s_draw = 0;
                s_botFull = 1;
            }
            break;
        case W_TOGGLE:
            set_param(g->id, !PT[g->id]);
            s_botFull = 1;
            break;
        case W_SEL: {
            int d = x < g->x + g->w / 2 ? -1 : 1;
            if (g->id == S_FRAME) s_frame = (s_frame + d + SYR_FRAMES) % SYR_FRAMES;
            else if (g->id == S_KEY) s_key = (s_key + d + 12) % 12;
            else if (g->id == S_SCALE) s_scale = (s_scale + d + 8) % 8;
            else {
                const SyrParamInfo *pi = &g_syrParams[g->id];
                int v = PT[g->id] + d;
                if (v > pi->max) v = pi->min;
                if (v < pi->min) v = pi->max;
                set_param(g->id, v);
            }
            s_botFull = 1;
            break;
        }
        case W_BTN:
            switch (g->id) {
            case A_DRAW: enter_draw(s_page == PG_OSCB); break;
            case A_DONE: s_draw = 0; break;
            case A_COPY: {
                int osc = s_page == PG_OSCB;
                if (s_frame < SYR_FRAMES - 1) {
                    memcpy(syrum_patch()->user[osc][s_frame + 1], syrum_patch()->user[osc][s_frame], SYR_DRAW_N);
                    s_frame++;
                    syrum_user_edit(osc, s_frame);
                }
                break;
            }
            case A_HOLD:
                s_hold = !s_hold;
                syrum_set_hold(s_hold);
                break;
            case A_CHORDS: s_chords = !s_chords; break;
            case A_STRUM: s_strum = !s_strum; break;
            case A_SAVE: save_user(); break;
            case A_CTYPE: s_ctype = g->arg; break;
            }
            s_botFull = 1;
            break;
        case W_SEG:
            if (g->id == SEG_MOD) s_mod = g->arg;
            else s_fx = g->arg;
            s_botFull = 1;
            break;
        case W_KNOB:
            if (s_lastTapW == g->id && s_frameNo - s_lastTapT < 18) {
                set_param(g->id, g_syrParams[g->id].def);
                s_lastTapW = -1;
                s_tw = -1;
                s_knobDirty = g->id;
            } else {
                s_lastTapW = g->id;
                s_lastTapT = s_frameNo;
                s_dragY = y;
                s_dragV = PT[g->id];
            }
            break;
        case W_SHAPE: shape_frame(s_page == PG_OSCB, g->id); break;
        case W_CANVAS:
            s_drawIdx = -1;
            if (s_preview < 0 && !syrum_voices()) {
                s_preview = base_note() + 12;
                syrum_note_on(s_preview, 100);
            }
            break;
        case W_KEYS: {
            int vel, nt = key_at(x, y, &vel);
            if (nt >= 0) {
                s_keyNote = nt;
                syrum_note_on(nt, vel);
            }
            break;
        }
        case W_PADS: {
            int pw = (COL_W - 3 * GAP) / 4, rx = x - COL_X, ry = y - KEYS_Y, col = rx / (pw + GAP), row = ry / (PAD_H + PAD_GAP);
            if (col < 4 && row < 2 && rx - col * (pw + GAP) < pw && ry - row * (PAD_H + PAD_GAP) < PAD_H) pad_on(row * 4 + col, 110);
            else s_tw = -1;
            break;
        }
        }
        return;
    }
}

static void touch_held(const W *w, int n, int x, int y)
{
    if (s_tw < 0 || s_tw >= n) return;
    const W *g = &w[s_tw];
    if (g->type == W_KNOB) {
        const SyrParamInfo *pi = &g_syrParams[g->id];
        int range = pi->max - pi->min, px = range > 24 ? 100 : 12 * range + 40, before = PT[g->id];
        set_param(g->id, s_dragV + (s_dragY - y) * range / px);
        if (PT[g->id] != before) s_knobDirty = g->id;
    } else if (g->type == W_KEYS) {
        int vel, nt = key_at(x, y, &vel);
        if (nt >= 0 && nt != s_keyNote) {
            if (s_keyNote >= 0) syrum_note_off(s_keyNote);
            s_keyNote = nt;
            syrum_note_on(nt, vel);
        }
    } else if (g->type == W_CANVAS) {
        int osc = s_page == PG_OSCB, rx = x - COL_X;
        rx = rx < 0 ? 0 : rx > COL_W - 1 ? COL_W - 1 : rx;
        int idx = rx * SYR_DRAW_N / COL_W, mid = CANVAS_Y + CANVAS_H / 2, amp = CANVAS_H / 2 - 4, val = (mid - y) * 127 / amp;
        val = val > 127 ? 127 : val < -127 ? -127 : val;
        int8_t *wv = syrum_patch()->user[osc][s_frame];
        if (s_drawIdx < 0) wv[idx] = (int8_t)val;
        else {
            int a = s_drawIdx, b = idx, va = s_drawVal, vb = val;
            if (a > b) {
                int t = a;
                a = b;
                b = t;
                t = va;
                va = vb;
                vb = t;
            }
            for (int k = a; k <= b; k++) wv[k] = (int8_t)(b == a ? vb : va + (vb - va) * (k - a) / (b - a));
        }
        if (idx != s_drawIdx || val != s_drawVal) {
            s_drawDirty = 1;
            s_canvasDirty = 1;
        }
        s_drawIdx = idx;
        s_drawVal = val;
    }
}

static void touch_up(void)
{
    if (s_keyNote >= 0) {
        syrum_note_off(s_keyNote);
        s_keyNote = -1;
    }
    if (s_pad >= 0) pad_off();
    if (s_preview >= 0) {
        syrum_note_off(s_preview);
        s_preview = -1;
    }
    if (s_drawDirty) {
        syrum_user_edit(s_page == PG_OSCB, s_frame);
        s_drawDirty = 0;
    }
    s_tw = -1;
    s_drawIdx = -1;
}

enum { TT_NONE, TT_NUM, TT_WT, TT_FILT, TT_CTX };
static int s_ttKind, s_ttArg;

static int in_rect(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }

static void ctx_params(int *px, int *py)
{
    int arg, kind = ctx_kind(&arg);
    if (kind == 0) {
        *px = arg ? P_E2_D : P_E1_R;
        *py = arg ? P_E2_AMT : P_E1_S;
    } else if (kind == 1) {
        *px = P_L1_RATE + arg * LFO_STRIDE;
        *py = P_L1_DEPTH + arg * LFO_STRIDE;
    } else {
        *px = arg == 0 ? P_D_DRIVE : arg == 1 ? P_DL_TIME : P_RV_SIZE;
        *py = arg == 0 ? P_D_MIX : arg == 1 ? P_DL_MIX : P_RV_MIX;
    }
}

static void go_page(int pg)
{
    if (s_page != pg) {
        s_page = pg;
        s_draw = 0;
        s_botFull = 1;
    }
}

static void top_touch_down(int x, int y)
{
    s_ttKind = TT_NONE;
    s_topDragX = x;
    s_topDragY = y;
    if (y < HDR_H) {
        if (in_rect(x, y, PRESET_X, 0, PRESET_W, HDR_H)) {
            step_preset(x < PRESET_X + PRESET_W / 2 ? -1 : 1);
            s_botFull = 1;
        } else if (x >= BW - TCOL_X - LOGO_W) set_swap(0);
        return;
    }
    for (int o = 0; o < 2; o++) {
        int px = o ? PAN_X1 : PAN_X0, b = o * OSC_STRIDE;
        if (!in_rect(x, y, px, UP_Y, PAN_W, UP_H)) continue;
        go_page(o ? PG_OSCB : PG_OSCA);
        if (y < UP_Y + PT_H + 1) {
            set_param(P_A_ON + b, !PT[P_A_ON + b]);
            s_botFull = 1;
        } else if (y < UP_Y + NAME_Y + NAME_H) {
            int v = PT[P_A_TBL + b] + (x < px + PAN_W / 2 ? -1 : 1);
            set_param(P_A_TBL + b, v < 0 ? SYR_TABLES - 1 : v >= SYR_TABLES ? 0 : v);
            s_botFull = 1;
        } else if (y < UP_Y + WT_Y) {
            int bw = 26, bx0 = px + 3 + (PAN_W - 6 - (4 * bw + 3 * 2)) / 2, i = (x - bx0) / (bw + 2);
            static const int ids[4] = { P_A_OCT, P_A_SEMI, P_A_FINE, P_A_UNI };
            if (i >= 0 && i < 4) {
                s_ttKind = TT_NUM;
                s_ttArg = ids[i] + b;
                s_topV0 = PT[s_ttArg];
            }
        } else {
            s_ttKind = TT_WT;
            s_ttArg = o;
        }
        break;
    }
    if (in_rect(x, y, PAN_X0, LO_Y, PAN_W, LO_H)) {
        go_page(PG_FILTER);
        if (y < LO_Y + PT_H + 1) {
            set_param(P_F_ON, !PT[P_F_ON]);
            s_botFull = 1;
        } else s_ttKind = TT_FILT;
    }
    if (in_rect(x, y, PAN_X1, LO_Y, PAN_W, LO_H)) {
        if (y < LO_Y + PT_H + 1) {
            if (s_page != PG_MOD) go_page(PG_MOD);
            else s_mod = (s_mod + 1) % 4;
            s_botFull = 1;
        } else {
            int a, b;
            ctx_params(&a, &b);
            s_ttKind = TT_CTX;
            s_topV0 = PT[a];
            s_topV1 = PT[b];
        }
    }
    if (s_ttKind == TT_WT || s_ttKind == TT_FILT) {}
}

static void top_touch_held(int x, int y)
{
    switch (s_ttKind) {
    case TT_NUM: {
        const SyrParamInfo *pi = &g_syrParams[s_ttArg];
        int range = pi->max - pi->min, px = range > 24 ? 100 : 6 * range + 30;
        set_param(s_ttArg, s_topV0 + (s_topDragY - y) * range / px);
        break;
    }
    case TT_WT: {
        int px = (s_ttArg ? PAN_X1 : PAN_X0) + 3 + 8, w = PAN_W - 6 - 16;
        set_param(P_A_WT + s_ttArg * OSC_STRIDE, (x - px) * 127 / w);
        break;
    }
    case TT_FILT: {
        int dy = LO_Y + PT_H + 2, dh = LO_H - PT_H - 18, px = PAN_X0 + 3 + 4, w = PAN_W - 6 - 8;
        set_param(P_F_CUT, (x - px) * 127 / w);
        set_param(P_F_RES, (dy + dh - 4 - y) * 127 / (dh - 8));
        break;
    }
    case TT_CTX: {
        int a, b;
        ctx_params(&a, &b);
        const SyrParamInfo *pa = &g_syrParams[a], *pb = &g_syrParams[b];
        set_param(a, s_topV0 + (x - s_topDragX) * (pa->max - pa->min) / 100);
        set_param(b, s_topV1 + (s_topDragY - y) * (pb->max - pb->min) / 60);
        break;
    }
    }
    if (s_ttKind != TT_NONE) s_botLazy = 1;
}

void syrum_ui_init(void)
{
    for (int i = 0; i <= 64; i++) s_exp45[i] = (int16_t)(4096.0 * exp(-4.5 * i / 64.0));
    for (int k = 0; k < 12; k++) s_meterThr[k] = (int)(32767.0 * pow(10.0, ((k + 0.5) * 42.0 / 11.0 - 42.0) / 20.0));
    if (!s_wtCache) s_wtCache = malloc(2 * sizeof(*s_wtCache));
    if (syrum_host_load_user(s_user, 8))
        for (int i = 0; i < 8; i++) s_userOk[i] = s_user[i].name[0] != 0;
}

void syrum_ui_open(void)
{
    const char *name = syrum_patch()->name;
    snprintf(s_name, sizeof(s_name), "%s", name);
    int f = syrum_preset_count();
    for (int i = 0; i < f + 8; i++) {
        SyrPatch p;
        if (i < f) syrum_preset_get(i, &p);
        else if (s_userOk[i - f]) p = s_user[i - f];
        else continue;
        if (!strcmp(p.name, name)) {
            s_preset = i;
            break;
        }
    }
    s_draw = 0;
    s_swap = 0;
    s_wtValid[0] = s_wtValid[1] = 0;
    top_update(1, 1);
    W w[48];
    bottom_full(w, build(w));
    s_botFull = 0;
    mark(0, 0, GH);
    mark(1, 0, GH);
}

void syrum_ui_close(void)
{
    touch_up();
    pad_off();
    s_aChord = 0;
    if (s_hold) {
        s_hold = 0;
        syrum_set_hold(0);
    }
    if (s_swap) {
        s_swap = 0;
        syrum_host_swap(0);
    }
}

void syrum_ui_frame(const SyrInput *in)
{
    static int wasTouch;
    W w[48];
    int n;
    s_frameNo++;

    if (in->down & K_UP) {
        step_preset(-1);
        s_botFull = 1;
    }
    if (in->down & K_DOWN) {
        step_preset(1);
        s_botFull = 1;
    }
    if (in->down & K_LEFT) {
        if (s_oct > 1) s_oct--;
        s_botFull = 1;
    }
    if (in->down & K_RIGHT) {
        if (s_oct < 6) s_oct++;
        s_botFull = 1;
    }
    if (in->down & K_L) {
        s_page = (s_page + NPAGES - 1) % NPAGES;
        s_draw = 0;
        s_botFull = 1;
    }
    if (in->down & K_R) {
        s_page = (s_page + 1) % NPAGES;
        s_draw = 0;
        s_botFull = 1;
    }
    if (in->down & K_START) {
        s_chords = !s_chords;
        s_botFull = 1;
    }
    if (in->down & K_SELECT) {
        s_hold = !s_hold;
        syrum_set_hold(s_hold);
        s_botFull = 1;
    }
    if (in->down & K_B) {
        if (s_draw) {
            s_draw = 0;
            s_botFull = 1;
        } else syrum_all_off();
    }
    if (in->down & K_X) {
        set_swap(!s_swap);
        touch_up();
        s_ttKind = TT_NONE;
        if (s_swap) toast("Touch to edit");
    }
    if (in->down & K_A) {
        pad_on(0, 110);
        s_aChord = 1;
    }
    if (!(in->held & K_A) && s_aChord && s_pad == 0 && !wasTouch) {
        pad_off();
        s_aChord = 0;
    }
    n = build(w);

    if (s_swap) {
        if (in->touch) {
            if (!wasTouch) top_touch_down(in->tx, in->ty);
            else top_touch_held(in->tx, in->ty);
        } else if (wasTouch) s_ttKind = TT_NONE;
    } else if (in->touch) {
        if (!wasTouch) touch_down(w, n, in->tx, in->ty);
        else touch_held(w, n, in->tx, in->ty);
    } else if (wasTouch) touch_up();
    wasTouch = in->touch;

    if (s_strumN && s_frameNo >= s_strumNext) {
        syrum_note_on(s_strumQ[s_padN - s_strumN], s_strumVel);
        s_strumN--;
        s_strumNext = s_frameNo + 2;
    }
    if (s_drawDirty && (s_frameNo & 3) == 0) {
        syrum_user_edit(s_page == PG_OSCB, s_frame);
        s_drawDirty = 0;
    }
    if (s_toastT > 0) s_toastT--;

    if (s_botLazy && (s_frameNo & 7) == 0) {
        s_botFull = 1;
        s_botLazy = 0;
    }
    if (s_botFull) {
        n = build(w);
        bottom_full(w, n);
        s_botFull = 0;
        s_knobDirty = -1;
        s_canvasDirty = 0;
        s_keySig = 0;
        s_graphSig = 0;
    }
    if (s_knobDirty >= 0) {
        for (int i = 0; i < n; i++)
            if (w[i].type == W_KNOB && w[i].id == s_knobDirty) {
                draw_widget(&g_bot, &w[i]);
                mark(1, w[i].y, w[i].h);
            }
        if (s_page == PG_FX) {
            const W *seg = find_type(w, n, W_SEG);
            if (seg) {
                draw_widget(&g_bot, seg);
                mark(1, ROWA_Y, ROWA_H);
            }
        }
        s_knobDirty = -1;
    }
    {
        int snap[5] = { 0, 0, 0, 0,
            (s_keyNote + 1) | (s_pad + 1) << 8 | s_oct << 16 | s_chords << 20 | s_key << 21 | s_scale << 25 | s_ctype << 28 };
        for (int nt = 0; nt < 128; nt++)
            if (key_lit(nt)) snap[nt >> 5] |= (int)(1u << (nt & 31));
        uint32_t ks = hsh(snap, 5);
        if (ks != s_keySig) {
            s_keySig = ks;
            const W *k = find_type(w, n, s_chords ? W_PADS : W_KEYS);
            if (k) {
                draw_widget(&g_bot, k);
                mark(1, KEYS_Y, KEYS_H);
            }
        }
    }
    if (s_canvasDirty && (s_frameNo & 1)) {
        draw_canvas(&g_bot);
        mark(1, CANVAS_Y, CANVAS_H);
        s_canvasDirty = 0;
    }
    if ((s_page == PG_MOD || s_page == PG_FX) && (s_frameNo & 1)) {
        const W *g = find_type(w, n, W_GRAPH);
        int st = 5, lv = 0;
        if (s_page == PG_MOD && s_mod < 2) lv = syrum_env_view(s_mod, &st) >> 7;
        int v[] = { s_page, s_mod, s_fx, (int)patch_sig(P_E1_A, P_RV_MIX), st, lv,
            s_page == PG_MOD && s_mod >= 2 ? (int)(syrum_lfo_phase(s_mod - 2) >> 25) : 0 };
        uint32_t gs = hsh(v, 7);
        if (g && gs != s_graphSig) {
            s_graphSig = gs;
            draw_widget(&g_bot, g);
            mark(1, g->y, g->h);
        }
    }

    top_update(0, s_frameNo % (syrum_host_cpu() > 55 ? 3 : 2) == 0);
}

void syrum_ui_audit_state(int page, int mod, int fx, int draw, int chords)
{
    s_page = page;
    s_mod = mod;
    s_fx = fx;
    s_draw = draw;
    s_chords = chords;
}

int syrum_ui_rects(SyrRect *out, int max)
{
    W w[48];
    int n = build(w), k = 0;
    for (int i = 0; i < n && k < max; i++) {
        out[k].x = w[i].x;
        out[k].y = w[i].y;
        out[k].w = w[i].w;
        out[k].h = w[i].h;
        out[k].type = w[i].type;
        out[k].screen = 1;
        out[k].what = "widget";
        k++;
    }
    return k;
}

#ifdef DSFL_SIM
void syrum_ui_redraw(void)
{
    W w[48];
    top_update(1, 1);
    bottom_full(w, build(w));
}
#endif
