#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "skin.h"
#include "audio_ds.h"

#define RULER_Y TITLE_H
#define RULER_H 10
#define GRID_Y (RULER_Y + RULER_H)
#define KROW 8
#define NROWS 18
#define KEY_W 24
#define GRID_X KEY_W
#define STEP_PX 14
#define GRID_W (16 * STEP_PX)

enum { D_NONE, D_MOVE, D_RESIZE, D_KEYS, D_BOX, D_GROUP, D_SCROLL };
enum { T_DRAW = 0, T_SLIDE, T_DEL, T_SEL, T_COUNT };

#define CLIP_MAX 64
static Note s_clip[CLIP_MAX];
static int s_clipN = -1, s_clipBar, s_clipPat;

static int pr_pages(App *a) { return (a->proj.pat[a->proj.curPat].lenSteps + 15) / 16; }
static int pat_ticks(App *a) { return a->proj.pat[a->proj.curPat].lenSteps * DSFL_TICKS_PER_STEP; }
static int tick_x(App *a, int t) { return GRID_X + (t - a->prPage * DSFL_TICKS_PER_BAR) * STEP_PX / DSFL_TICKS_PER_STEP; }
static int row_y(App *a, int key) { return GRID_Y + (NROWS - 1 - (key - a->prLowKey)) * KROW; }

static int grid_ticks(int snap)
{
    int g = (snap == 16 || snap == 32) ? 32 : snap;
    while (g * STEP_PX / DSFL_TICKS_PER_STEP < 6) g *= 2;
    return g;
}

const char *snap_name(int t)
{
    switch (t) {
    case 6: return "1/64";
    case 12: return "1/32";
    case 16: return "1/16T";
    case 24: return "1/16";
    case 32: return "1/8T";
    case 48: return "1/8";
    case 96: return "1/4";
    default: return "?";
    }
}

#define MAX_LABELS 48
static int16_t s_labX[MAX_LABELS], s_labY[MAX_LABELS], s_labW[MAX_LABELS];
static int s_labN;

static int label_free(int x, int y, int w)
{
    for (int i = 0; i < s_labN; i++)
        if (x < s_labX[i] + s_labW[i] + 2 && s_labX[i] < x + w + 2 && y - s_labY[i] < KROW + 2 && s_labY[i] - y < KROW + 2) return 0;
    return s_labN < MAX_LABELS;
}

static void draw_note(Surf *s, int x, int y, int w, const Note *n, int sel, int ghost)
{
    char b[8];
    if (w < 3) w = 3;
    if (ghost) {
        gfx_blend(s, x, y + 1, w - 1, KROW - 1, C_GHOST, 6);
        gfx_round_rect(s, x, y + 1, w - 1, KROW - 1, gfx_mix(C_PR_BG, C_GHOST, 9));
        return;
    }
    Col f = sel ? C_NOTE_SEL : C_NOTE, d = sel ? C_NOTE_SEL_DK : C_NOTE_DK;
    gfx_round(s, x, y, w, KROW + 1, d);
    gfx_grad(s, x + 1, y + 1, w - 2, KROW - 1, gfx_mix(f, HEXC(0xFFFFFF), 3), f);
    if (n->flags & NOTE_SLIDE) {
        for (int i = 0; i < 5 && i < w - 2; i++) gfx_vline(s, x + 1 + i, y + KROW - 1 - i, i + 1, d);
    } else if (w >= 18) {
        key_name(n->key, b);
        int tw = gfx_text_w(F_SMALL, b);
        if (tw + 4 <= w && label_free(x, y, tw)) {
            s_labX[s_labN] = (int16_t)x;
            s_labY[s_labN] = (int16_t)y;
            s_labW[s_labN++] = (int16_t)tw;
            gfx_text(s, F_SMALL, x + 2, y - 2, b, C_TEXT_DARK);
        }
    }
    if (w >= 8) {
        gfx_vline(s, x + w - 3, y + 2, KROW - 3, d);
        if (sel) gfx_vline(s, x + w - 5, y + 2, KROW - 3, d);
    }
}

static uint16_t s_gStart[DSFL_MAX_NOTES];
static uint8_t s_gKey[DSFL_MAX_NOTES];

void pr_clear_marks(App *a)
{
    if (a->prMarks) {
        memset(a->prMark, 0, sizeof(a->prMark));
        a->prMarks = 0;
    }
}

static int marked(App *a, int i) { return i >= 0 && i < DSFL_MAX_NOTES && a->prMark[i]; }

static void set_mark(App *a, int i, int on)
{
    if (i < 0 || i >= DSFL_MAX_NOTES || !a->prMark[i] == !on) return;
    a->prMark[i] = (uint8_t)(on != 0);
    a->prMarks += on ? 1 : -1;
}

static void remove_note(App *a, int i)
{
    Project *p = &a->proj;
    int last = p->noteCount - 1;
    set_mark(a, i, 0);
    app_lock();
    engine_note_remove(p, i);
    app_unlock();
    if (i != last && last >= 0) {
        a->prMark[i] = a->prMark[last];
        a->prMark[last] = 0;
    }
    if (a->prSel == last) a->prSel = i;
    else if (a->prSel == i) a->prSel = -1;
}

static void delete_marked(App *a)
{
    Project *p = &a->proj;
    int n = 0;
    for (int i = p->noteCount - 1; i >= 0; i--)
        if (a->prMark[i]) {
            remove_note(a, i);
            n++;
        }
    pr_clear_marks(a);
    a->prSel = -1;
    char m[32];
    snprintf(m, sizeof(m), "Deleted %d notes", n);
    app_status(a, m);
    ui_mark_all(a);
}

static void move_marked(App *a, int dt, int dk, int fromOrig)
{
    Project *p = &a->proj;
    int ptk = pat_ticks(a), lo = -100000, hi = 100000, klo = -127, khi = 127;
    for (int i = 0; i < p->noteCount; i++) {
        if (!a->prMark[i]) continue;
        int st = fromOrig ? s_gStart[i] : p->notes[i].start, k = fromOrig ? s_gKey[i] : p->notes[i].key;
        if (-st > lo) lo = -st;
        if (ptk - p->notes[i].len - st < hi) hi = ptk - p->notes[i].len - st;
        if (-k > klo) klo = -k;
        if (127 - k < khi) khi = 127 - k;
    }
    dt = dt < lo ? lo : dt > hi ? hi : dt;
    dk = dk < klo ? klo : dk > khi ? khi : dk;
    app_lock();
    for (int i = 0; i < p->noteCount; i++) {
        if (!a->prMark[i]) continue;
        int st = fromOrig ? s_gStart[i] : p->notes[i].start, k = fromOrig ? s_gKey[i] : p->notes[i].key;
        p->notes[i].start = (uint16_t)(st + dt);
        p->notes[i].key = (uint8_t)(k + dk);
    }
    app_unlock();
}

static void pr_copy(App *a)
{
    Project *p = &a->proj;
    int b0 = a->prPage * DSFL_TICKS_PER_BAR, sel = a->prMarks > 0;
    if (sel) {
        int first = 1 << 30;
        for (int i = 0; i < p->noteCount; i++)
            if (a->prMark[i] && p->notes[i].start < first) first = p->notes[i].start;
        b0 = first / DSFL_TICKS_PER_BAR * DSFL_TICKS_PER_BAR;
    }
    s_clipN = 0;
    s_clipBar = b0 / DSFL_TICKS_PER_BAR;
    s_clipPat = p->curPat;
    for (int i = 0; i < p->noteCount && s_clipN < CLIP_MAX; i++) {
        const Note *n = &p->notes[i];
        if (sel ? !a->prMark[i] : (n->pat != p->curPat || n->ch != a->sel || n->start < b0 || n->start >= b0 + DSFL_TICKS_PER_BAR))
            continue;
        if (n->start < b0) continue;
        s_clip[s_clipN] = *n;
        s_clip[s_clipN].start = (uint16_t)(n->start - b0);
        s_clipN++;
    }
    char m[64];
    if (sel) snprintf(m, sizeof(m), "Copied %d picked notes", s_clipN);
    else snprintf(m, sizeof(m), "Copied %d notes from bar %d", s_clipN, a->prPage + 1);
    app_status(a, s_clipN ? m : "No notes in this bar to copy");
    if (!s_clipN) s_clipN = -1;
}

static void pr_paste(App *a)
{
    Project *p = &a->proj;
    if (s_clipN <= 0) {
        app_status(a, "Copy a bar first");
        return;
    }
    int bar = a->prPage;
    if (p->curPat == s_clipPat && bar == s_clipBar) bar++;
    if (bar >= DSFL_MAX_STEPS / 16) {
        app_status(a, "Pattern is full (4 bars)");
        return;
    }
    app_lock();
    Pattern *pt = &p->pat[p->curPat];
    if (pt->lenSteps < (bar + 1) * 16) pt->lenSteps = (uint8_t)((bar + 1) * 16);
    int b0 = bar * DSFL_TICKS_PER_BAR, added = 0;
    for (int i = 0; i < s_clipN; i++) {
        int end = b0 + s_clip[i].start + s_clip[i].len, need = (end + DSFL_TICKS_PER_BAR - 1) / DSFL_TICKS_PER_BAR * 16;
        if (need > DSFL_MAX_STEPS) need = DSFL_MAX_STEPS;
        if (pt->lenSteps < need) pt->lenSteps = (uint8_t)need;
    }
    pr_clear_marks(a);
    for (int i = 0; i < s_clipN; i++) {
        Note n = s_clip[i];
        n.start = (uint16_t)(n.start + b0);
        n.pat = p->curPat;
        n.ch = (uint8_t)a->sel;
        if (n.start + n.len > pt->lenSteps * DSFL_TICKS_PER_STEP) continue;
        int k = engine_note_add(p, &n);
        if (k >= 0) {
            added++;
            set_mark(a, k, 1);
        }
    }
    app_unlock();
    s_clipBar = bar;
    s_clipPat = p->curPat;
    a->prPage = bar;
    a->prSel = -1;
    char m[64];
    snprintf(m, sizeof(m), "Pasted %d notes into bar %d", added, bar + 1);
    app_status(a, m);
    ui_mark_all(a);
}

void piano_draw(App *a, Surf *s)
{
    Project *p = &a->proj;
    char b[24];
    ui_titlebar_to(s, p->ch[a->sel].name, NULL, 83);
    ui_button(s, 86, 1, 27, 13, "Copy", 0);
    ui_button(s, 114, 1, 29, 13, "Paste", 0);
    if (s_clipN <= 0) gfx_blend(s, 114, 1, 29, 13, C_TITLE_BOT, 8);

    static const char *tools[T_COUNT] = { "Draw", "Slide", "Del", "Sel" };
    static const int order[T_COUNT] = { T_DRAW, T_SLIDE, T_SEL, T_DEL };
    for (int k = 0; k < T_COUNT; k++) ui_button(s, 144 + k * 28, 1, 27, 13, tools[order[k]], a->prTool == order[k]);

    gfx_grad(s, 0, RULER_Y, GW, RULER_H, HEXC(0x2C3439), HEXC(0x252C30));
    gfx_hline(s, 0, RULER_Y + RULER_H - 1, GW, C_BORDER);
    {
        int gl = grid_ticks(a->prSnap), beat = DSFL_TICKS_PER_STEP * 4;
        for (int t = 0; t < DSFL_TICKS_PER_BAR; t += gl)
            if (t % beat) gfx_vline(s, tick_x(a, a->prPage * DSFL_TICKS_PER_BAR + t), RULER_Y + 6, RULER_H - 7, HEXC(0x434E55));
        for (int bt = 0; bt < 4; bt++) {
            int x = GRID_X + bt * 4 * STEP_PX;
            sprintf(b, bt ? "%d.%d" : "%d", a->prPage + 1, bt + 1);
            gfx_text(s, F_SMALL, x + 2, RULER_Y - 2, b, bt ? C_TEXT_DIM : C_TEXT);
            gfx_vline(s, x, RULER_Y + 2, RULER_H - 3, HEXC(0x55626A));
        }
    }
    if (pr_pages(a) > 1) {
        sprintf(b, "%d/%d", a->prPage + 1, pr_pages(a));
        int w = (int)strlen(b) * 4 + 3;
        gfx_round(s, GRID_X - 3 - w, RULER_Y + 1, w, 7, C_ACCENT);
        gfx_tiny(s, GRID_X - 3 - w + 2, RULER_Y + 2, b, ui_ink(C_ACCENT));
    }

    for (int r = 0; r < NROWS; r++) {
        int key = a->prLowKey + (NROWS - 1 - r);
        int y = GRID_Y + r * KROW;
        gfx_fill(s, GRID_X, y, GRID_W, KROW, key_is_black(key) ? C_PR_BLACK : C_PR_BG);
        if (key % 12 == 0) gfx_hline(s, GRID_X, y + KROW - 1, GRID_W, HEXC(0x4A5A62));
    }
    int patEnd = pat_ticks(a), t0g = a->prPage * DSFL_TICKS_PER_BAR;
    int gl = grid_ticks(a->prSnap);
    for (int t = 0; t <= DSFL_TICKS_PER_BAR; t += gl) {
        int x = tick_x(a, t0g + t);
        if (x >= GW) continue;
        int beat = DSFL_TICKS_PER_STEP * 4;
        Col c = t % DSFL_TICKS_PER_BAR == 0 ? C_PR_BAR : t % beat == 0 ? HEXC(0x4A5B63) : C_PR_BEAT;
        if (gl % 32 == 0 && gl % beat && t % beat) c = gfx_mix(C_PR_BEAT, HEXC(0x4A5B63), 8);
        gfx_vline(s, x, GRID_Y, NROWS * KROW, c);
    }
    if (gl % 32 == 0)
        for (int t = 0; t < DSFL_TICKS_PER_BAR; t += DSFL_TICKS_PER_STEP * 4)
            gfx_vline(s, tick_x(a, t0g + t), GRID_Y, NROWS * KROW, t ? HEXC(0x4A5B63) : C_PR_BAR);
    if (patEnd < t0g + DSFL_TICKS_PER_BAR) {
        int xe = tick_x(a, patEnd > t0g ? patEnd : t0g);
        gfx_blend(s, xe + 1, GRID_Y, GRID_X + GRID_W - xe - 1, NROWS * KROW, HEXC(0x000000), 7);
    }

    int t0 = a->prPage * DSFL_TICKS_PER_BAR, t1 = t0 + DSFL_TICKS_PER_BAR;
    s_labN = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < p->noteCount; i++) {
            const Note *n = &p->notes[i];
            if (n->pat != p->curPat) continue;
            int mine = n->ch == a->sel;
            if (mine != pass) continue;
            if (n->start + n->len <= t0 || n->start >= t1) continue;
            if (n->key < a->prLowKey || n->key >= a->prLowKey + NROWS) continue;
            int x0 = tick_x(a, n->start), x1 = tick_x(a, n->start + n->len);
            if (x0 < GRID_X) x0 = GRID_X;
            if (x1 > GRID_X + GRID_W) x1 = GRID_X + GRID_W;
            draw_note(s, x0, row_y(a, n->key), x1 - x0, n, i == a->prSel || (mine && a->prMark[i]), !mine);
        }
    if (a->drag == D_BOX) {
        int bx0 = a->dragB < a->dragC ? a->dragB : a->dragC, bx1 = a->dragB < a->dragC ? a->dragC : a->dragB;
        int by0 = a->prBoxY0 < a->prBoxY1 ? a->prBoxY0 : a->prBoxY1, by1 = a->prBoxY0 < a->prBoxY1 ? a->prBoxY1 : a->prBoxY0;
        gfx_blend(s, bx0, by0, bx1 - bx0 + 1, by1 - by0 + 1, HEXC(0x9CC7DA), 4);
        gfx_rect(s, bx0, by0, bx1 - bx0 + 1, by1 - by0 + 1, HEXC(0xDCE2E6));
    }

    for (int r = 0; r < NROWS; r++) {
        int key = a->prLowKey + (NROWS - 1 - r);
        int y = GRID_Y + r * KROW;
        if (key_is_black(key)) {
            gfx_fill(s, 0, y, KEY_W, KROW, KEYC(C_KEY_WHITE));
            gfx_fill(s, 0, y + 1, 15, KROW - 2, KEYC(C_KEY_BLACK));
            gfx_hline(s, 0, y + 1, 15, HEXC(0x3E464B));
        } else {
            gfx_fill(s, 0, y, KEY_W, KROW, KEYC(C_KEY_WHITE));
            int k = key % 12;
            if (k == 4 || k == 11 || k == 0) gfx_hline(s, 0, y + (k == 0 ? KROW - 1 : 0), KEY_W, HEXC(0xA9B0B5));
            if (k == 0) gfx_text_r(s, F_SMALL, KEY_W - 4, y - 2, key_name(key, b), KEYC(HEXC(0x3A4248)));
        }
    }
    gfx_vline(s, KEY_W - 1, GRID_Y, NROWS * KROW, C_BORDER);
    gfx_fill(s, 0, GRID_Y + NROWS * KROW, GW, DOCK_Y - (GRID_Y + NROWS * KROW), C_WIN_DARK);
    ui_scrollbar(s, GRID_X + GRID_W, GRID_Y, GW - GRID_X - GRID_W, NROWS * KROW, 127 - NROWS - a->prLowKey, NROWS, 128);
}

void piano_top(App *a, Surf *s)
{
    Project *p = &a->proj;
    char t[48], v[16];
    snprintf(t, sizeof(t), "Piano roll - %s  (%s)", p->ch[a->sel].name, p->pat[p->curPat].name);
    ui_window(s, 3, PANEL_Y + 3, 250, 150, t);

    int ox = 9, oy = PANEL_Y + 21, ow = 238, oh = 54;
    ui_panel(s, ox, oy, ow, oh);
    int len = pat_ticks(a), lo = 127, hi = 0;
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != p->curPat) continue;
        if (n->key < lo) lo = n->key;
        if (n->key > hi) hi = n->key;
    }
    if (hi < lo) {
        lo = a->prLowKey;
        hi = lo + NROWS;
    }
    lo -= 2;
    hi += 2;
    for (int b = 1; b * DSFL_TICKS_PER_BAR < len; b++)
        gfx_vline(s, ox + 1 + b * DSFL_TICKS_PER_BAR * (ow - 2) / len, oy + 1, oh - 2, HEXC(0x3A464D));
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < p->noteCount; i++) {
            const Note *n = &p->notes[i];
            if (n->pat != p->curPat || (n->ch == a->sel) != pass) continue;
            int x0 = ox + 1 + n->start * (ow - 2) / len, x1 = ox + 1 + (n->start + n->len) * (ow - 2) / len;
            int y = oy + oh - 3 - (n->key - lo) * (oh - 6) / (hi - lo);
            gfx_fill(s, x0, y, x1 - x0 > 1 ? x1 - x0 - 1 : 1, 2, pass ? (i == a->prSel ? C_NOTE_SEL : C_NOTE) : HEXC(0x5E727B));
        }
    if (!p->notesIn[p->curPat][a->sel]) {
        const Pattern *pt = &p->pat[p->curPat];
        int rows = p->numChannels > 8 ? 8 : p->numChannels, rh = rows ? (oh - 4) / rows : 1;
        for (int c = 0; c < rows; c++)
            for (int st = 0; st < pt->lenSteps; st++)
                if (pt->steps[c][st].on)
                    gfx_fill(s, ox + 2 + st * DSFL_TICKS_PER_STEP * (ow - 4) / len, oy + 2 + c * rh, 2, rh - 1 > 1 ? rh - 1 : 1,
                            HEXC(0x3E4C54));
    }
    if (len > DSFL_TICKS_PER_BAR) {
        int vx0 = ox + 1 + a->prPage * DSFL_TICKS_PER_BAR * (ow - 2) / len;
        int vx1 = ox + 1 + (a->prPage + 1) * DSFL_TICKS_PER_BAR * (ow - 2) / len;
        if (vx0 < ox + 1) vx0 = ox + 1;
        if (vx1 > ox + ow - 1) vx1 = ox + ow - 1;
        if (vx1 - vx0 > 2) gfx_rect(s, vx0, oy + 1, vx1 - vx0, oh - 2, gfx_mix(C_ACCENT, C_LCD_BG, 5));
    }
    if (!p->notesIn[p->curPat][a->sel]) {
        static const char *hint = "Tap the grid below to draw notes";
        int hw = gfx_text_w(F_SMALL, hint) + 10, hy = oy + oh / 2 - 6;
        gfx_fill(s, ox + (ow - hw) / 2, hy, hw, 13, HEXC(0x232A2E));
        gfx_text_c(s, F_SMALL, ox, ow, hy + 1, hint, C_TEXT_DIM);
    }

    const Note *sn = (a->prSel >= 0 && a->prSel < p->noteCount) ? &p->notes[a->prSel] : NULL;
    char kn[8];
    if (sn)
        snprintf(t, sizeof(t), "%s  bar %d.%d  %s%s", key_name(sn->key, kn), sn->start / DSFL_TICKS_PER_BAR + 1,
                sn->start % DSFL_TICKS_PER_BAR / DSFL_TICKS_PER_STEP + 1, (sn->flags & NOTE_SLIDE) ? "slide" : "note", "");
    else t[0] = 0;
    gfx_text(s, F_SMALL, 10, oy + oh + 2, t, C_TEXT);

    int y = PANEL_Y + 118;
    sprintf(v, "%d", p->bpm);
    ui_knob(s, 36, y, 9, "TEMPO", v, p->bpm, DSFL_BPM_MIN, DSFL_BPM_MAX, 0, a->param == P_BPM);
    sprintf(v, "%d", sn ? sn->vel : 0);
    ui_knob(s, 96, y, 9, "VEL", sn ? v : "-", sn ? sn->vel : 0, 0, 127, 0, a->param == P_NOTE_VEL);
    if (sn) sprintf(v, "%d.%d st", sn->len / DSFL_TICKS_PER_STEP, sn->len % DSFL_TICKS_PER_STEP * 10 / DSFL_TICKS_PER_STEP);
    ui_knob(s, 156, y, 9, "LENGTH", sn ? v : "-", sn ? sn->len : 0, 0, 4 * DSFL_TICKS_PER_BAR, 0, a->param == P_NOTE_LEN);
    ui_knob(s, 216, y, 9, "SNAP", snap_name(a->prSnap), a->prSnap, 6, 96, 0, a->param == P_SNAP);
}

void piano_head(App *a, Surf *s)
{
    if (!a->tr.playing || (int)(a->tr.step / 16) != a->prPage) return;
    int x = GRID_X + (a->tr.step % 16) * STEP_PX;
    gfx_vline(s, x, GRID_Y, NROWS * KROW, C_ACCENT);
    gfx_tri(s, x - 3, RULER_Y + 4, 7, 5, 2, C_ACCENT);
    ui_ov_rect(x - 3, RULER_Y + 4, 7, GRID_Y + NROWS * KROW - RULER_Y - 4);
}

void piano_top_head(App *a, Surf *s)
{
    if (!a->tr.playing) return;
    int ox = 9, oy = PANEL_Y + 21, ow = 238, oh = 54, len = pat_ticks(a);
    int x = ox + 1 + a->tr.step * DSFL_TICKS_PER_STEP * (ow - 2) / len;
    gfx_vline(s, x, oy + 1, oh - 2, HEXC(0xFFFFFF));
    ui_ov_rect(x, oy + 1, 1, oh - 2);
}

static int touch_tick(App *a, int x) { return a->prPage * DSFL_TICKS_PER_BAR + (x - GRID_X) * DSFL_TICKS_PER_STEP / STEP_PX; }
static int touch_key(App *a, int y) { return a->prLowKey + (NROWS - 1 - (y - GRID_Y) / KROW); }

// The scrollbar right of the grid: put the thumb's middle under the stylus (same sizes as ui_scrollbar).
static void scroll_to(App *a, int y)
{
    int h = NROWS * KROW, span = 128 - NROWS, th = h * NROWS / 128;
    if (th < 6) th = 6;
    int first = h > th ? ((y - GRID_Y - th / 2) * span + (h - th) / 2) / (h - th) : 0;
    first = first < 0 ? 0 : first > span - 1 ? span - 1 : first;
    int low = 127 - NROWS - first;
    if (low != a->prLowKey) {
        a->prLowKey = low;
        a->dirtyBot = 1;
    }
}

static int tool_at(int x)
{
    static const int order[T_COUNT] = { T_DRAW, T_SLIDE, T_SEL, T_DEL };
    int k = (x - 144) / 28;
    return order[k < 0 ? 0 : k > 3 ? 3 : k];
}

static void box_pick(App *a, int add)
{
    Project *p = &a->proj;
    int bx0 = a->dragB < a->dragC ? a->dragB : a->dragC, bx1 = a->dragB < a->dragC ? a->dragC : a->dragB;
    int by0 = a->prBoxY0 < a->prBoxY1 ? a->prBoxY0 : a->prBoxY1, by1 = a->prBoxY0 < a->prBoxY1 ? a->prBoxY1 : a->prBoxY0;
    if (!add) pr_clear_marks(a);
    int t0 = touch_tick(a, bx0), t1 = touch_tick(a, bx1);
    int k1 = touch_key(a, by0), k0 = touch_key(a, by1);
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != p->curPat || n->ch != a->sel) continue;
        if (n->key < k0 || n->key > k1 || n->start > t1 || n->start + n->len <= t0) continue;
        set_mark(a, i, 1);
    }
    char m[40];
    snprintf(m, sizeof(m), a->prMarks ? "%d notes picked: drag, D-pad, B = delete" : "Nothing picked", a->prMarks);
    app_status(a, m);
}

void piano_touch(App *a, Input *in)
{
    Project *p = &a->proj;
    int x = in->tx, y = in->ty;
    if (in->tup) {
        if (a->drag == D_BOX) box_pick(a, (in->held & KEY_L) != 0);
        else if (a->drag == D_GROUP && !a->plMoved && a->dragA >= 0) {
            if (a->prMarkToggle) set_mark(a, a->dragA, 0);
        }
        if (a->drag == D_BOX || a->drag == D_GROUP) ui_mark_all(a);
        a->drag = D_NONE;
        return;
    }

    if (in->tdown) {
        a->drag = D_NONE;
        if (y < TITLE_H) {
            if (x >= 144 && x < 256) {
                int t = tool_at(x);
                if (t == T_DEL && a->prMarks) delete_marked(a);
                else {
                    a->prTool = t;
                    if (t != T_SEL) pr_clear_marks(a);
                }
                ui_mark_all(a);
            } else if (x >= 86 && x < 113) {
                pr_copy(a);
                a->dirtyBot = 1;
            } else if (x >= 113 && x < 143) pr_paste(a);
            return;
        }
        if (y < GRID_Y) {
            if (pr_pages(a) > 1) {
                a->prPage = (a->prPage + (x < 128 ? pr_pages(a) - 1 : 1)) % pr_pages(a);
                ui_mark_all(a);
            }
            return;
        }
        if (y >= GRID_Y + NROWS * KROW) return;
        if (x < KEY_W) {
            a->drag = D_KEYS;
            a->dragB = a->prLowKey;
            act_audition(a, a->sel, touch_key(a, y) - DSFL_ROOT_KEY);
            return;
        }
        if (x >= GRID_X + GRID_W) {
            a->drag = D_SCROLL;
            scroll_to(a, y);
            return;
        }

        int tick = touch_tick(a, x), key = touch_key(a, y);
        int idx = engine_note_at(p, p->curPat, a->sel, tick, key);
        int endGrab = -1;
        if (a->prTool == T_DRAW || a->prTool == T_SLIDE) {
            int best = 99;
            for (int i = 0; i < p->noteCount; i++) {
                const Note *n = &p->notes[i];
                if (n->pat != p->curPat || n->ch != a->sel || n->key != key) continue;
                int ex = tick_x(a, n->start + n->len), d = x - ex;
                if (d >= -2 && d < STEP_PX / 2 + 2 && d < best && (idx < 0 || idx == i)) {
                    best = d;
                    endGrab = i;
                }
            }
            if (endGrab >= 0) idx = endGrab;
        }
        if (a->prTool == T_SEL) {
            if (idx < 0) {
                a->drag = D_BOX;
                a->dragB = a->dragC = x;
                a->prBoxY0 = a->prBoxY1 = y;
                return;
            }
            a->prMarkToggle = marked(a, idx);
            set_mark(a, idx, 1);
            for (int i = 0; i < p->noteCount; i++)
                if (a->prMark[i]) {
                    s_gStart[i] = p->notes[i].start;
                    s_gKey[i] = p->notes[i].key;
                }
            a->drag = D_GROUP;
            a->dragA = idx;
            a->plMoved = 0;
            a->prGroupDT = a->prGroupDK = 0;
            a->prSel = idx;
            if (!(p->notes[idx].flags & NOTE_SLIDE)) act_audition(a, a->sel, p->notes[idx].key - DSFL_ROOT_KEY);
            ui_mark_all(a);
            return;
        }
        int del = a->prTool == T_DEL || (in->held & KEY_L);
        if (idx >= 0) {
            a->prTapNote = idx;
            a->prTapFrame = a->frameNo;
            if (del) {
                a->prTapNote = -1;
                remove_note(a, idx);
                a->prSel = -1;
            } else {
                Note *n = &p->notes[idx];
                a->prSel = idx;
                int nx0 = tick_x(a, n->start), nx1 = tick_x(a, n->start + n->len), w = nx1 - nx0;
                int zone = w <= 14 ? w * 2 / 3 : (w * 2 / 5 > 6 ? (w * 2 / 5 < 14 ? w * 2 / 5 : 14) : 6);
                a->drag = (idx == endGrab || x >= nx1 - zone) ? D_RESIZE : D_MOVE;
                a->dragA = idx;
                a->dragB = n->start;
                a->dragC = n->key;
                if (!(n->flags & NOTE_SLIDE)) act_audition(a, a->sel, n->key - DSFL_ROOT_KEY);
            }
        } else if (!del) {
            int snapped = tick / a->prSnap * a->prSnap;
            int len = a->prLastLen;
            if (snapped + len > pat_ticks(a)) len = pat_ticks(a) - snapped;
            if (len < 1) return;
            Note n = { (uint16_t)snapped, (uint16_t)len, (uint8_t)key, 100, (uint8_t)a->sel, p->curPat,
                (uint8_t)((a->prTool == T_SLIDE || (in->held & KEY_R)) ? NOTE_SLIDE : 0), { 0, 0, 0 } };
            app_lock();
            idx = engine_note_add(p, &n);
            app_unlock();
            if (idx < 0) {
                app_status(a, "Note limit reached");
                return;
            }
            a->prSel = idx;
            a->drag = D_MOVE;
            a->dragA = idx;
            a->dragB = n.start;
            a->dragC = n.key;
            if (!(n.flags & NOTE_SLIDE)) act_audition(a, a->sel, key - DSFL_ROOT_KEY);
        }
        ui_mark_all(a);
        return;
    }

    if (a->drag == D_BOX) {
        int cx = x < GRID_X ? GRID_X : x >= GRID_X + GRID_W ? GRID_X + GRID_W - 1 : x;
        int cy = y < GRID_Y ? GRID_Y : y >= GRID_Y + NROWS * KROW ? GRID_Y + NROWS * KROW - 1 : y;
        if (cx != a->dragC || cy != a->prBoxY1) {
            a->dragC = cx;
            a->prBoxY1 = cy;
            a->dirtyBot = 1;
        }
        return;
    }
    if (a->drag == D_GROUP) {
        int dx = x - in->startX, dy = y - in->startY;
        if (!a->plMoved && dx * dx + dy * dy < 16) return;
        a->plMoved = 1;
        int dt = dx * DSFL_TICKS_PER_STEP / STEP_PX;
        dt = (dt + (dt >= 0 ? a->prSnap / 2 : -a->prSnap / 2)) / a->prSnap * a->prSnap;
        int dk = -(dy / KROW);
        if (dt != a->prGroupDT || dk != a->prGroupDK) {
            a->prGroupDT = dt;
            a->prGroupDK = dk;
            move_marked(a, dt, dk, 1);
            ui_mark_all(a);
        }
        return;
    }
    if (a->drag == D_SCROLL) {
        scroll_to(a, y);
        return;
    }
    if (a->drag == D_KEYS) {
        int k = a->dragB + (y - in->startY) / KROW;
        a->prLowKey = k < 0 ? 0 : k > 127 - NROWS ? 127 - NROWS : k;
        a->dirtyBot = 1;
        return;
    }
    if ((a->drag == D_MOVE || a->drag == D_RESIZE) && a->dragA < p->noteCount) {
        Note *n = &p->notes[a->dragA];
        int ptk = pat_ticks(a);
        if (a->drag == D_MOVE) {
            int dt = (x - in->startX) * DSFL_TICKS_PER_STEP / STEP_PX;
            int st = (a->dragB + dt + a->prSnap / 2) / a->prSnap * a->prSnap;
            if (st < 0) st = 0;
            if (st + n->len > ptk) st = ptk - n->len;
            int key = a->dragC - (y - in->startY) / KROW;
            key = key < 0 ? 0 : key > 127 ? 127 : key;
            if (st != n->start || key != n->key) {
                int oldKey = n->key;
                app_lock();
                n->start = (uint16_t)st;
                n->key = (uint8_t)key;
                app_unlock();
                if (key != oldKey && !(n->flags & NOTE_SLIDE)) act_audition(a, a->sel, key - DSFL_ROOT_KEY);
                ui_mark_all(a);
            }
        } else {
            int end = (touch_tick(a, x) + a->prSnap / 2) / a->prSnap * a->prSnap;
            int len = end - n->start;
            if (len < a->prSnap) len = a->prSnap;
            if (n->start + len > ptk) len = ptk - n->start;
            if (len != n->len) {
                app_lock();
                n->len = (uint16_t)len;
                app_unlock();
                a->prLastLen = len;
                ui_mark_all(a);
            }
        }
    }
}

void piano_keys(App *a, Input *in)
{
    int step = (in->held & KEY_R) ? 12 : 1;
    if (a->prMarks && !(in->held & KEY_Y)) {
        int dt = ((in->rep & KEY_RIGHT) ? a->prSnap : 0) - ((in->rep & KEY_LEFT) ? a->prSnap : 0);
        int dk = ((in->rep & KEY_UP) ? step : 0) - ((in->rep & KEY_DOWN) ? step : 0);
        if (dt || dk) {
            move_marked(a, dt, dk, 0);
            ui_mark_all(a);
        }
        if (in->down & KEY_B) delete_marked(a);
    } else {
        if (in->rep & KEY_UP) {
            a->prLowKey += step;
            if (a->prLowKey > 127 - NROWS) a->prLowKey = 127 - NROWS;
            a->dirtyBot = 1;
        }
        if (in->rep & KEY_DOWN) {
            a->prLowKey -= step;
            if (a->prLowKey < 0) a->prLowKey = 0;
            a->dirtyBot = 1;
        }
        if ((in->down & KEY_B) && a->prSel >= 0 && a->prSel < a->proj.noteCount) {
            remove_note(a, a->prSel);
            a->prSel = -1;
            ui_mark_all(a);
        }
    }
    if (in->down & KEY_A) {
        a->prTool = (a->prTool + 1) % T_COUNT;
        if (a->prTool != T_SEL) pr_clear_marks(a);
        ui_mark_all(a);
    }
    if ((in->down & KEY_Y) && (in->held & KEY_L)) pr_copy(a);
    else if ((in->down & KEY_Y) && (in->held & KEY_R)) pr_paste(a);
    else if (in->down & KEY_Y) act_audition(a, a->sel, 0);
    if (a->tr.playing && !a->followLock && pr_pages(a) > 1 && a->tr.step / 16 != a->prPage && a->drag == D_NONE) {
        a->prPage = a->tr.step / 16;
        a->dirtyBot = 1;
    }
    if (a->prPage >= pr_pages(a)) a->prPage = 0;
}
