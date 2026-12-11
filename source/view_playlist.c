#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "audio_ds.h"
#include "automation.h"

#define RULER_Y TITLE_H
#define RULER_H 11
#define TRK_Y (RULER_Y + RULER_H)
#define TRK_H 18
#define HDR_W 40
#define BAR_W 19
#define VIS_BARS 11

enum { D_NONE, D_SCROLL, D_CLIP, D_ERASE, D_RESIZE, D_RULER, D_LOOP, D_HDR, D_APT, D_ADRAW };
#define VIS_ROWS 8
#define LANE_U 2
#define LANE_H (LANE_U * TRK_H)
#define C_LANE HEXC(0xF2A65A)
#define C_AUDIO HEXC(0x4FA7B8)

static const char *track_name(App *a, int t, char *out, int len)
{
    const Project *p = &a->proj;
    int best = -1;
    for (int i = 0; i < DSFL_MAX_CLIPS; i++)
        if (p->clips[i].used && p->clips[i].track == t && (best < 0 || p->clips[i].bar < p->clips[best].bar)) best = i;
    if (best < 0) {
        snprintf(out, len, "Trk %d", t + 1);
        return out;
    }
    const Clip *c = &p->clips[best];
    return ui_fit_name((c->flags & CLIP_AUDIO) ? p->ch[c->pat].name : p->pat[c->pat].name, HDR_W - 14, out, len);
}

static int audio_bars(App *a, int ch)
{
    uint32_t fr = audio_frames(ch), rate = audio_sample_rate(ch);
    if (!fr || !rate) return 1;
    int src = a->proj.ch[ch].srcBpm;
    uint64_t num = (uint64_t)fr * (src ? src : a->proj.bpm), den = (uint64_t)rate * 240u;
    int b = (int)(src ? (num + den / 2) / den : (num + den - 1) / den);
    return b < 1 ? 1 : b > 64 ? 64 : b;
}

static const Clip *brush_cut(App *a)
{
    const Clip *c = &a->plBrushCut;
    if (!c->used || ((c->flags & CLIP_AUDIO) && c->pat >= a->proj.numChannels)) return NULL;
    int same = (c->flags & CLIP_AUDIO) ? a->plBrushAudio == c->pat : (a->plBrushAudio < 0 && a->plBrush == c->pat);
    return same ? c : NULL;
}

static int brush_bars(App *a)
{
    const Clip *cut = brush_cut(a);
    if (cut) return engine_clip_bars(&a->proj, cut);
    return a->plBrushAudio >= 0 ? audio_bars(a, a->plBrushAudio) : engine_pattern_bars(&a->proj, a->plBrush);
}

static int place_brush(App *a, int t, int bar)
{
    Project *p = &a->proj;
    const Clip *cut = brush_cut(a);
    app_lock();
    int ni = cut                    ? engine_clip_place(p, cut, t, bar, -1)
             : a->plBrushAudio >= 0 ? engine_clip_add_audio(p, t, bar, a->plBrushAudio, audio_bars(a, a->plBrushAudio))
                                    : engine_clip_add(p, t, bar, a->plBrush);
    app_unlock();
    return ni;
}

static void pl_duplicate(App *a, int ci)
{
    Project *p = &a->proj;
    Clip c = p->clips[ci];
    int len = engine_clip_bars(p, &c), at = c.bar + len, ni = -1;
    for (; at + len <= DSFL_PL_BARS && ni < 0; at++) {
        app_lock();
        ni = engine_clip_place(p, &c, c.track, at, -1);
        app_unlock();
    }
    if (ni < 0) {
        app_status(a, "No room to duplicate");
        return;
    }
    a->plSel = ni;
    a->plCurBar = p->clips[ni].bar;
    a->plCurT = c.track;
    if (a->plCurBar >= a->plScroll + VIS_BARS) a->plScroll = a->plCurBar - VIS_BARS + 1;
    app_status(a, "Clip duplicated");
}

static void pick_up(App *a, const Clip *c)
{
    a->plBrushCut = *c;
    a->plBrushCut.used = (c->off || c->len) ? 1 : 0;
    if (c->flags & CLIP_AUDIO) a->plBrushAudio = c->pat;
    else {
        a->plBrushAudio = -1;
        a->plBrush = c->pat;
    }
}

static int bar_x(App *a, int bar);
static void pl_drop_target(App *a, int *nb, int *nt)
{
    int b = a->dragB + (a->plGhostDX + (a->plGhostDX >= 0 ? BAR_W / 2 : -BAR_W / 2)) / BAR_W;
    int t = a->dragC + (a->plGhostDY + (a->plGhostDY >= 0 ? TRK_H / 2 : -TRK_H / 2)) / TRK_H;
    *nb = b < 0 ? 0 : b >= DSFL_PL_BARS ? DSFL_PL_BARS - 1 : b;
    *nt = t < 0 ? 0 : t >= DSFL_PL_TRACKS ? DSFL_PL_TRACKS - 1 : t;
}

static int bar_x(App *a, int bar) { return HDR_W + (bar - a->plScroll) * BAR_W; }

static int lane_n(const App *a) { return auto_count(&a->proj); }
static int max_rows(const App *a)
{
    int m = DSFL_PL_TRACKS + lane_n(a) * LANE_U - VIS_ROWS;
    return m < 0 ? 0 : m;
}
static void clamp_rows(App *a)
{
    int m = max_rows(a);
    if (a->plRows > m) a->plRows = m;
    if (a->plRows < 0) a->plRows = 0;
}
static int trk_y(const App *a, int t) { return TRK_Y + (t - a->plRows) * TRK_H; }
static int trk_vis(const App *a, int t) { return t >= a->plRows && t < a->plRows + VIS_ROWS; }
static int lane_y(const App *a, int l) { return TRK_Y + (DSFL_PL_TRACKS + l * LANE_U - a->plRows) * TRK_H; }
static int row_at(const App *a, int y) { return (y - TRK_Y) / TRK_H + a->plRows; }
#define ROWS_Y1 (TRK_Y + VIS_ROWS * TRK_H)

static uint32_t x_tick(App *a, int x)
{
    int px = x - HDR_W;
    if (px < 0) px = 0;
    int32_t t = a->plScroll * DSFL_TICKS_PER_BAR + px * DSFL_TICKS_PER_BAR / BAR_W;
    t = (t + 3) / 6 * 6;
    return t < 0 ? 0 : t > 0xFFFF ? 0xFFFF : (uint32_t)t;
}
static int tick_x(App *a, uint32_t t)
{
    return HDR_W + (int)(((int32_t)t - a->plScroll * DSFL_TICKS_PER_BAR) * BAR_W / DSFL_TICKS_PER_BAR);
}
static int val_y(const AutoLane *l, int y0, int v)
{
    int lo = 0, hi = 127;
    auto_range(l->param, &lo, &hi);
    return y0 + LANE_H - 4 - (v - lo) * (LANE_H - 7) / (hi > lo ? hi - lo : 1);
}
static int y_val(const AutoLane *l, int y0, int y)
{
    int lo = 0, hi = 127;
    auto_range(l->param, &lo, &hi);
    int span = LANE_H - 7, py = y0 + LANE_H - 4 - y;
    int v = lo + (py * (hi - lo) + span / 2) / span;
    return v < lo ? lo : v > hi ? hi : v;
}

static void lane_status(App *a, int lane, int v)
{
    char t[16], b[12], val[16], m[48];
    autorec_lane_label(&a->proj, lane, t, sizeof(t), b, sizeof(b));
    autorec_format(a->proj.lane[lane].param, v, val, sizeof(val));
    snprintf(m, sizeof(m), "%s %s  %s", t, b, val);
    app_status(a, m);
}

static int lerp_pt(const AutoPt *p0, const AutoPt *p1, uint32_t t)
{
    int32_t span = (int32_t)p1->t - (int32_t)p0->t;
    if (span <= 0) return p1->v;
    int32_t num = (int32_t)(p1->v - p0->v) * (int32_t)(t - p0->t);
    return p0->v + (num >= 0 ? (num + span / 2) / span : -((-num + span / 2) / span));
}

static void draw_lane(App *a, Surf *s, int li)
{
    Project *p = &a->proj;
    const AutoLane *l = &p->lane[li];
    int y0 = lane_y(a, li), sel = li == a->plLane;
    if (y0 + LANE_H <= TRK_Y || y0 >= ROWS_Y1) return;
    gfx_fill(s, HDR_W, y0, GW - HDR_W, LANE_H, HEXC(0x2B3338));
    for (int i = 0; i <= VIS_BARS; i++) {
        int bar = a->plScroll + i, x = bar_x(a, bar);
        if (x < GW) gfx_vline(s, x, y0, LANE_H, bar % 4 == 0 ? HEXC(0x4A565E) : HEXC(0x38434A));
    }
    gfx_hline(s, HDR_W, y0 + LANE_H - 1, GW - HDR_W, C_BORDER);
    gfx_grad(s, 0, y0, HDR_W, LANE_H, sel ? HEXC(0x5A4A36) : HEXC(0x434C53), sel ? HEXC(0x47392A) : HEXC(0x384047));
    gfx_hline(s, 0, y0 + LANE_H - 1, HDR_W, C_BORDER);
    gfx_vline(s, HDR_W - 1, y0, LANE_H, C_BORDER);
    char top[16], bot[12], fit[16];
    autorec_lane_label(p, li, top, sizeof(top), bot, sizeof(bot));
    gfx_text(s, F_SMALL, 4, y0 + 4, ui_fit_name(top, HDR_W - 6, fit, sizeof(fit)), C_TEXT);
    gfx_text(s, F_SMALL, 4, y0 + 17, bot, C_LANE);
    if (!l->n) {
        gfx_text(s, F_SMALL, HDR_W + 6, y0 + 12, "Draw here, or record with REC", C_TEXT_DIM);
        return;
    }
    int prevY = -1, k = 0;
    for (int x = HDR_W; x < GW; x++) {
        uint32_t t = (uint32_t)(a->plScroll * DSFL_TICKS_PER_BAR) + (uint32_t)((x - HDR_W) * DSFL_TICKS_PER_BAR / BAR_W);
        while (k < l->n && l->pt[k].t <= t) k++;
        int v = k == 0 ? l->pt[0].v : k == l->n ? l->pt[l->n - 1].v : lerp_pt(&l->pt[k - 1], &l->pt[k], t);
        int y = val_y(l, y0, v);
        gfx_vline(s, x, y + 1, y0 + LANE_H - 3 - y, gfx_mix(C_LANE, HEXC(0x2B3338), 12));
        if (prevY >= 0) {
            int a0 = prevY < y ? prevY : y, a1 = prevY < y ? y : prevY;
            gfx_vline(s, x, a0, a1 - a0 + 1, C_LANE);
        } else gfx_pixel_blend(s, x, y, C_LANE, 16);
        prevY = y;
    }
    if (!sel) return;
    int lastX = -99;
    for (int i = 0; i < l->n; i++) {
        int x = tick_x(a, l->pt[i].t), y = val_y(l, y0, l->pt[i].v);
        if (x < HDR_W - 2 || x > GW + 2) continue;
        int big = i == a->plPt;
        if (!big && x - lastX < 6) continue;
        lastX = x;
        int r = big ? 2 : 1;
        int x0 = x - r < HDR_W ? HDR_W : x - r, x1 = x + r >= GW ? GW - 1 : x + r;
        gfx_fill(s, x0, y - r, x1 - x0 + 1, 2 * r + 1, big ? HEXC(0xFFFFFF) : HEXC(0xFFE0B8));
    }
}

static void clip_preview(App *a, Surf *s, int pat, int x, int y, int w, int h, int barOff, int bars, Col c)
{
    Project *p = &a->proj;
    const Pattern *pt = &p->pat[pat];
    int steps = bars * 16;
    for (int ch = 0; ch < p->numChannels; ch++) {
        int yy = y + (ch * (h - 1)) / (p->numChannels > 1 ? p->numChannels : 1);
        if (p->notesIn[pat][ch]) continue;
        for (int st = 0; st < steps; st++) {
            int idx = (barOff * 16 + st) % (pt->lenSteps ? pt->lenSteps : 16);
            if (!pt->steps[ch][idx].on) continue;
            gfx_pixel_blend(s, x + 1 + st * (w - 2) / steps, yy, c, 12);
        }
    }
    int plen = (pt->lenSteps ? pt->lenSteps : 16) * DSFL_TICKS_PER_STEP, span = bars * DSFL_TICKS_PER_BAR;
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != pat) continue;
        for (int rep = -(barOff * DSFL_TICKS_PER_BAR / plen) * plen; rep < span + barOff * DSFL_TICKS_PER_BAR; rep += plen) {
            int st = n->start + rep - barOff * DSFL_TICKS_PER_BAR, en = st + n->len;
            if (en <= 0 || st >= span) continue;
            if (st < 0) st = 0;
            if (en > span) en = span;
            int yy = y + h - 2 - (n->key % 24) * (h - 3) / 24;
            gfx_hline(s, x + 1 + st * (w - 2) / span, yy, (en - st) * (w - 2) / span, c);
        }
    }
}

void pl_draw(App *a, Surf *s)
{
    Project *p = &a->proj;
    char b[24];
    ui_titlebar(s, "Playlist", NULL);
    ui_button(s, 56, 1, 26, 13, "Draw", a->plTool == 0);
    ui_button(s, 83, 1, 20, 13, "Del", a->plTool == 1);
    ui_button(s, 104, 1, 20, 13, "Cut", a->plTool == 2);
    ui_button(s, 125, 1, 30, 13, "+Wav", 0);

    int au = a->plBrushAudio >= 0;
    Col bc = au ? C_AUDIO : PAT_COL(p->pat[a->plBrush].color);
    ui_button(s, 156, 1, 13, 13, NULL, 0);
    gfx_tri(s, 160, 4, 4, 6, 1, C_TEXT);
    gfx_round(s, 170, 1, 70, 13, C_BORDER);
    gfx_fill(s, 171, 2, 68, 11, bc);
    if (au) {
        for (int i = 0; i < 7; i++) gfx_vline(s, 174 + i * 2, 7 - (i * 5 % 4), 1 + (i * 5 % 4) * 2, ui_ink(bc));
    }
    {
        char bn[16];
        gfx_text(s, F_SMALL, au ? 190 : 174, 1,
                ui_fit_name(au ? p->ch[a->plBrushAudio].name : p->pat[a->plBrush].name, au ? 48 : 62, bn, sizeof(bn)), ui_ink(bc));
    }
    ui_button(s, 241, 1, 13, 13, NULL, 0);
    gfx_tri(s, 246, 4, 4, 6, 0, C_TEXT);

    gfx_grad(s, 0, RULER_Y, GW, RULER_H, HEXC(0x2C3439), HEXC(0x252C30));
    gfx_hline(s, 0, RULER_Y + RULER_H - 1, GW, C_BORDER);
    for (int i = 0; i < VIS_BARS; i++) {
        int bar = a->plScroll + i, x = bar_x(a, bar);
        sprintf(b, "%d", bar + 1);
        if (x + 2 + gfx_text_w(F_SMALL, b) < GW && (bar < 99 || bar % 2 == 0))
            gfx_text(s, F_SMALL, x + 3, RULER_Y - 2, b, (bar % 4 == 0) ? C_TEXT : C_TEXT_DIM);
        gfx_vline(s, x, RULER_Y + 3, RULER_H - 4, HEXC(0x55626A));
    }
    int songBars = engine_song_bars(p);
    if (songBars > a->plScroll && songBars < a->plScroll + VIS_BARS)
        gfx_tri(s, bar_x(a, songBars) - 3, RULER_Y + RULER_H - 5, 6, 4, 2, C_TEXT_DIM);
    int loop = p->loopEnd > p->loopStart;
    if (loop) {
        int x0 = bar_x(a, p->loopStart), x1 = bar_x(a, p->loopEnd);
        if (x0 < HDR_W) x0 = HDR_W;
        if (x1 > GW) x1 = GW;
        if (x1 > x0) {
            gfx_blend(s, x0, RULER_Y + 1, x1 - x0, RULER_H - 2, HEXC(0x7DD34F), 6);
            gfx_hline(s, x0, RULER_Y + RULER_H - 2, x1 - x0, C_GREEN);
        }
    }
    if (p->playFrom >= a->plScroll && p->playFrom < a->plScroll + VIS_BARS) {
        int x = bar_x(a, p->playFrom);
        gfx_fill(s, x, RULER_Y + 1, 2, RULER_H - 2, C_ACCENT);
        gfx_tri(s, x + 2, RULER_Y + 1, 4, 5, 0, C_ACCENT);
    }

    clamp_rows(a);
    for (int t = 0; t < DSFL_PL_TRACKS; t++) {
        if (!trk_vis(a, t)) continue;
        int y = trk_y(a, t);
        gfx_fill(s, HDR_W, y, GW - HDR_W, TRK_H, (t & 1) ? C_PL_BG2 : C_PL_BG);
        for (int i = 0; i <= VIS_BARS; i++) {
            int bar = a->plScroll + i, x = bar_x(a, bar);
            if (x < GW) gfx_vline(s, x, y, TRK_H, bar % 4 == 0 ? HEXC(0x55626A) : HEXC(0x434E55));
        }
        gfx_hline(s, HDR_W, y + TRK_H - 1, GW - HDR_W, HEXC(0x2C3439));
        int muted = (p->plMute >> t) & 1;
        gfx_grad(s, 0, y, HDR_W, TRK_H, HEXC(0x4A555D), HEXC(0x3E484F));
        gfx_hline(s, 0, y + TRK_H - 1, HDR_W, C_BORDER);
        gfx_vline(s, HDR_W - 1, y, TRK_H, C_BORDER);
        gfx_led(s, 6, y + 9, 1, muted ? HEXC(0x7D868C) : C_GREEN);
        track_name(a, t, b, sizeof(b));
        gfx_text(s, F_SMALL, 12, y + 3, b, muted ? C_TEXT_DIM : C_TEXT);
        if (muted) gfx_blend(s, HDR_W, y, GW - HDR_W, TRK_H - 1, HEXC(0x000000), 5);
    }
    if (loop) {
        for (int k = 0; k < 2; k++) {
            int x = bar_x(a, k ? p->loopEnd : p->loopStart);
            int rows = DSFL_PL_TRACKS - a->plRows;
            if (x >= HDR_W && x < GW && rows > 0) gfx_vline(s, x, TRK_Y, rows * TRK_H, HEXC(0x7DD34F));
        }
    }

    static uint16_t ord[DSFL_MAX_CLIPS];
    int nOrd = 0;
    for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
        const Clip *c = &p->clips[i];
        if (!c->used || !trk_vis(a, c->track)) continue;
        if (c->bar + engine_clip_bars(p, c) <= a->plScroll || c->bar >= a->plScroll + VIS_BARS) continue;
        int k = nOrd++;
        while (k > 0 && p->clips[ord[k - 1]].bar > c->bar) {
            ord[k] = ord[k - 1];
            k--;
        }
        ord[k] = (uint16_t)i;
    }
    for (int oi = 0; oi < nOrd; oi++) {
        int i = ord[oi];
        const Clip *c = &p->clips[i];
        int bars = engine_clip_bars(p, c);
        int lblEnd = c->bar + bars;
        for (int oj = oi + 1; oj < nOrd; oj++) {
            const Clip *o = &p->clips[ord[oj]];
            if (o->track == c->track && o->bar < lblEnd) lblEnd = o->bar;
        }
        int x = bar_x(a, c->bar), w = bars * BAR_W - 1, y = trk_y(a, c->track) + 1;
        int barOff = 0;
        if (x < HDR_W) {
            barOff = (HDR_W - x) / BAR_W;
            x += barOff * BAR_W;
            w -= barOff * BAR_W;
            bars -= barOff;
        }
        if (x + w > GW) w = GW - x;
        int cau = (c->flags & CLIP_AUDIO) != 0;
        Col pc = cau ? C_AUDIO : PAT_COL(p->pat[c->pat].color);
        gfx_round(s, x, y, w, TRK_H - 2, gfx_mix(pc, C_BORDER, 9));
        gfx_fill(s, x + 1, y + 1, w - 2, TRK_H - 4, gfx_mix(pc, HEXC(0x1A1F22), 8));
        gfx_fill(s, x + 1, y + 1, w - 2, 6, pc);
        int lw = bar_x(a, lblEnd) - x - 1;
        if (lw > w) lw = w;
        if (lw >= 14) {
            char cn[16];
            gfx_text(s, F_SMALL, x + 2, y - 2, ui_fit_name(cau ? p->ch[c->pat].name : p->pat[c->pat].name, lw - 4, cn, sizeof(cn)),
                    HEXC(0xFFFFFF));
        }
        if (cau) {
            const int8_t *wv = audio_wave(c->pat);
            int full = audio_bars(a, c->pat) * BAR_W - 1, off = (barOff + c->off) * BAR_W, mid = y + 11;
            if (wv)
                for (int j = 1; j < w - 1; j++) {
                    int bin = (off + j) * WAVE_BINS / (full ? full : 1);
                    if (bin >= WAVE_BINS) break;
                    int lo = wv[bin * 2], hi = wv[bin * 2 + 1];
                    int y0 = mid - hi * 4 / 128, y1 = mid - lo * 4 / 128;
                    gfx_vline(s, x + j, y0, y1 - y0 + 1, gfx_mix(pc, HEXC(0xFFFFFF), 8));
                }
        } else clip_preview(a, s, c->pat, x, y + 8, w, TRK_H - 11, barOff, bars, gfx_mix(pc, HEXC(0xFFFFFF), 8));
        if (i == a->plSel) {
            gfx_round_rect(s, x, y, w, TRK_H - 2, HEXC(0xFFFFFF));
            if (c->bar + engine_clip_bars(p, c) <= a->plScroll + VIS_BARS && a->plTool == 0)
                gfx_fill(s, x + w - 3, y + 4, 2, TRK_H - 9, HEXC(0xFFFFFF));
        }
        if (c->off) gfx_vline(s, x, y + 2, TRK_H - 6, HEXC(0xFFFFFF));
        if (a->drag == D_CLIP && a->plMoved && i == a->dragA) gfx_blend(s, x, y, w, TRK_H - 2, C_PL_BG, 10);
    }

    if (a->plCurBar >= a->plScroll && a->plCurBar < a->plScroll + VIS_BARS && trk_vis(a, a->plCurT)) {
        int x = bar_x(a, a->plCurBar), y = trk_y(a, a->plCurT);
        Col cc = a->plFocus == 0 ? (a->plTool ? HEXC(0xE0605A) : HEXC(0xFFFFFF)) : HEXC(0x7D868C);
        gfx_rect(s, x, y, BAR_W + 1, TRK_H, cc);
        gfx_fill(s, x, y, 3, 3, cc);
    }

    if (a->drag == D_CLIP && a->plMoved && a->dragA >= 0) {
        const Clip *c = &p->clips[a->dragA];
        int bars = engine_clip_bars(p, c), w = bars * BAR_W - 1;
        int nb, nt;
        pl_drop_target(a, &nb, &nt);
        int tx = bar_x(a, nb), ty = trk_y(a, nt) + 1;
        if (trk_vis(a, nt)) gfx_round_rect(s, tx, ty, w, TRK_H - 2, HEXC(0xFFFFFF));
        int gx = bar_x(a, a->dragB) + a->plGhostDX, gy = trk_y(a, a->dragC) + 1 + a->plGhostDY;
        if (gy < TRK_Y) gy = TRK_Y;
        if (gy > trk_y(a, DSFL_PL_TRACKS - 1) + 1) gy = trk_y(a, DSFL_PL_TRACKS - 1) + 1;
        int cx0 = gx < HDR_W ? HDR_W : gx, cx1 = gx + w > GW ? GW : gx + w;
        if (cx1 > cx0) {
#ifdef DSFL_SIM
            extern void sim_overlay(const Surf *, int, int, int, int);
            sim_overlay(s, cx0, gy, cx1 - cx0, TRK_H - 2);
#endif
            Col pc = (c->flags & CLIP_AUDIO) ? C_AUDIO : PAT_COL(p->pat[c->pat].color);
            gfx_fill(s, cx0, gy, cx1 - cx0, TRK_H - 2, gfx_mix(C_PL_BG, pc, 9));
            gfx_fill(s, cx0, gy, cx1 - cx0, 5, pc);
            gfx_rect(s, cx0, gy, cx1 - cx0, TRK_H - 2, gfx_mix(pc, HEXC(0xFFFFFF), 6));
            char cn[16];
            gfx_text(s, F_SMALL, cx0 + 2, gy - 2,
                    ui_fit_name((c->flags & CLIP_AUDIO) ? p->ch[c->pat].name : p->pat[c->pat].name, cx1 - cx0 - 4, cn, sizeof(cn)),
                    HEXC(0xFFFFFF));
        }
    }

    for (int i = 0; i < DSFL_AUTO_LANES; i++)
        if (p->lane[i].used) draw_lane(a, s, i);
    gfx_fill(s, 0, ROWS_Y1, GW, DOCK_Y - ROWS_Y1, C_WIN_DARK);
    if (max_rows(a)) ui_scrollbar(s, GW - 3, TRK_Y, 3, VIS_ROWS * TRK_H, a->plRows, VIS_ROWS, DSFL_PL_TRACKS + lane_n(a) * LANE_U);
}

void pl_head(App *a, Surf *s)
{
    if (!a->tr.playing || !a->proj.songMode) return;
    int x = bar_x(a, a->tr.bar) + (a->tr.step % 16) * BAR_W / 16;
    if (x < HDR_W || x >= GW) return;
    gfx_vline(s, x, TRK_Y, VIS_ROWS * TRK_H, C_ACCENT);
    gfx_tri(s, x - 3, RULER_Y + 1, 7, 5, 2, C_ACCENT);
    ui_ov_rect(x - 3, RULER_Y + 1, 7, ROWS_Y1 - RULER_Y - 1);
}

#define OV_X 9
#define OV_Y (PANEL_Y + 20)
#define OV_W 238
#define OV_H 84

void pl_top_head(App *a, Surf *s)
{
    Project *p = &a->proj;
    if (!a->tr.playing || !p->songMode) return;
    int bars = engine_song_bars(p), span = bars > 16 ? ((bars + 7) / 8) * 8 : 16;
    int x = OV_X + 1 + (a->tr.bar * 16 + a->tr.step % 16) * (OV_W - 2) / (span * 16);
    gfx_vline(s, x, OV_Y + 1, OV_H - 2, HEXC(0xFFFFFF));
    ui_ov_rect(x, OV_Y + 1, 1, OV_H - 2);
}

void pl_top(App *a, Surf *s)
{
    Project *p = &a->proj;
    char t[48];
    int bars = engine_song_bars(p);
    int secs = bars * 4 * 60 / (p->bpm ? p->bpm : 140);
    if (bars) snprintf(t, sizeof(t), "Song  %d bars  %d:%02d", bars, secs / 60, secs % 60);
    else snprintf(t, sizeof(t), "Song  (empty)");
    ui_window(s, 3, PANEL_Y + 3, 250, 150, t);
    const char *mode = p->songMode ? "SONG" : "PAT";
    int mw = gfx_text_w(F_SMALL, mode) + 8;
    gfx_round(s, 248 - mw, PANEL_Y + 5, mw, 10, p->songMode ? C_ACCENT : HEXC(0x56626A));
    gfx_text(s, F_SMALL, 252 - mw, PANEL_Y + 4, mode, p->songMode ? HEXC(0x1A1F22) : C_TEXT);

    ui_panel(s, OV_X, OV_Y, OV_W, OV_H);
    int span = bars > 16 ? ((bars + 7) / 8) * 8 : 16, th = (OV_H - 2) / DSFL_PL_TRACKS;
    for (int b = 0; b < span; b += 4) gfx_vline(s, OV_X + 1 + b * (OV_W - 2) / span, OV_Y + 1, OV_H - 2, HEXC(0x2E3A42));
    if (p->loopEnd > p->loopStart) {
        int lx0 = OV_X + 1 + p->loopStart * (OV_W - 2) / span, lx1 = OV_X + 1 + p->loopEnd * (OV_W - 2) / span;
        if (lx1 > OV_X + OV_W - 1) lx1 = OV_X + OV_W - 1;
        if (lx1 > lx0) gfx_blend(s, lx0, OV_Y + 1, lx1 - lx0, OV_H - 2, C_GREEN, 2);
    }
    for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
        const Clip *c = &p->clips[i];
        if (!c->used) continue;
        int x0 = OV_X + 1 + c->bar * (OV_W - 2) / span, x1 = OV_X + 1 + (c->bar + engine_clip_bars(p, c)) * (OV_W - 2) / span;
        int w = x1 - x0 - 1 > 1 ? x1 - x0 - 1 : 1, y = OV_Y + 1 + c->track * th;
        Col cc = (c->flags & CLIP_AUDIO) ? C_AUDIO : PAT_COL(p->pat[c->pat].color);
        gfx_fill(s, x0, y, w, th - 1, cc);
        gfx_hline(s, x0, y, w, gfx_mix(cc, HEXC(0xFFFFFF), 5));
    }
    if (!bars) gfx_text_c(s, F_SMALL, OV_X, OV_W, OV_Y + OV_H / 2 - 5, "Tap the playlist to place patterns", C_TEXT_DIM);
    int vx0 = OV_X + 1 + a->plScroll * (OV_W - 2) / span, vx1 = OV_X + 1 + (a->plScroll + VIS_BARS) * (OV_W - 2) / span;
    if (vx1 > OV_X + OV_W - 1) vx1 = OV_X + OV_W - 1;
    gfx_rect(s, vx0, OV_Y + 1, vx1 - vx0, OV_H - 2, gfx_mix(C_ACCENT, C_LCD_BG, 6));

    int ty = OV_Y + OV_H + 6, tw = 76, th2 = 38;
    for (int k = 0; k < 3; k++) {
        int tx = OV_X + k * (tw + 5), foc = a->plFocus == k + 1 && k < 2;
        gfx_round(s, tx, ty, tw, th2, foc ? C_ACCENT : C_BORDER);
        Col bg = k < 2 ? C_LCD_BG : (a->plBrushAudio >= 0 ? C_AUDIO : PAT_COL(p->pat[a->plBrush].color));
        gfx_fill(s, tx + 1, ty + 1, tw - 2, th2 - 2, bg);
        static const char *lab[3] = { "TEMPO", "SWING", "BRUSH" };
        gfx_text(s, F_SMALL, tx + 5, ty + 1, lab[k], k < 2 ? (foc ? C_ACCENT : C_TEXT_DIM) : gfx_mix(ui_ink(bg), bg, 5));
        if (k == 0) snprintf(t, sizeof(t), "%d", p->bpm);
        else if (k == 1) snprintf(t, sizeof(t), "%d%%", p->swing);
        if (k < 2) gfx_text_c(s, F_TITLE, tx, tw, ty + 14, t, foc ? HEXC(0xFFC27A) : C_ACCENT);
        else {
            char nm[16];
            gfx_text_c(s, F_BODY, tx, tw, ty + 17,
                    ui_fit_name(a->plBrushAudio >= 0 ? p->ch[a->plBrushAudio].name : p->pat[a->plBrush].name, tw - 8, nm, sizeof(nm)),
                    ui_ink(bg));
        }
        if (foc) {
            gfx_tri(s, tx + tw - 12, ty + 15, 7, 4, 3, C_ACCENT);
            gfx_tri(s, tx + tw - 12, ty + 26, 7, 4, 2, C_ACCENT);
        }
    }
}

static void erase_at(App *a, int x, int y)
{
    Project *p = &a->proj;
    if (x < HDR_W || y < TRK_Y || y >= ROWS_Y1) return;
    int t = row_at(a, y);
    if (t >= DSFL_PL_TRACKS) return;
    int ci = engine_clip_at(p, t, a->plScroll + (x - HDR_W) / BAR_W);
    if (ci < 0) return;
    app_lock();
    engine_clip_remove(p, ci);
    app_unlock();
    if (a->plSel == ci) a->plSel = -1;
    ui_mark_all(a);
}

void pl_touch(App *a, Input *in)
{
    Project *p = &a->proj;
    if (in->tup) {
        if (a->drag == D_HDR && !a->plMoved) {
            int r = a->dragC;
            if (r < DSFL_PL_TRACKS) {
                if (in->held & KEY_L) p->plMute = (uint8_t)(p->plMute == (uint8_t)(0xFFu ^ (1u << r)) ? 0 : (0xFFu ^ (1u << r)));
                else p->plMute ^= (uint8_t)(1u << r);
            } else {
                int li = (r - DSFL_PL_TRACKS) / LANE_U;
                if (li < lane_n(a)) {
                    if (a->plTool == 1) {
                        app_lock();
                        auto_remove(p, li);
                        app_unlock();
                        autorec_forget();
                        a->plLane = -1;
                        a->plPt = -1;
                        clamp_rows(a);
                        app_status(a, "Lane deleted. L+B undoes it");
                    } else {
                        a->plLane = li;
                        a->plPt = -1;
                        char t[16], b[12], m[72];
                        autorec_lane_label(p, li, t, sizeof(t), b, sizeof(b));
                        snprintf(m, sizeof(m), "%s %s: draw or drag points. Y deletes", t, b);
                        app_status(a, m);
                    }
                }
            }
        }
        if (a->drag == D_ADRAW && a->plLane >= 0 && a->plLane < lane_n(a)) {
            AutoLane *l = &p->lane[a->plLane];
            int lo = 0, hi = 127;
            auto_range(l->param, &lo, &hi);
            uint32_t t0 = (uint32_t)(a->dragB < a->dragA ? a->dragB : a->dragA), t1 = (uint32_t)(a->dragB < a->dragA ? a->dragA : a->dragB);
            app_lock();
            auto_simplify(l, t0, t1, (hi - lo) / 50 > 1 ? (hi - lo) / 50 : 1);
            app_unlock();
            a->plPt = -1;
            ui_mark_all(a);
        }
        if (a->drag == D_APT || a->drag == D_ADRAW) g_autoHold = 0;
        if (a->drag == D_CLIP && a->dragA >= 0 && a->plMoved) {
            Clip *c = &p->clips[a->dragA];
            int nb, nt;
            pl_drop_target(a, &nb, &nt);
            if (nb != c->bar || nt != c->track) {
                Clip k = *c;
                app_lock();
                int ni = engine_clip_place(p, &k, nt, nb, a->dragA);
                app_unlock();
                if (ni < 0) app_status(a, "Overlaps another clip");
                else {
                    a->plSel = ni;
                    a->plCurBar = nb;
                    a->plCurT = nt;
                }
            }
        }
        if (a->drag == D_RULER && !a->plMoved) {
            int bar = a->dragC;
            app_lock();
            p->playFrom = (uint16_t)bar;
            app_unlock();
            char m[40];
            snprintf(m, sizeof(m), "Song plays from bar %d", bar + 1);
            app_status(a, m);
        }
        if (a->drag == D_LOOP) {
            char m[48];
            if (p->loopEnd > p->loopStart) snprintf(m, sizeof(m), "Loop bars %d-%d  (L+tap ruler: off)", p->loopStart + 1, p->loopEnd);
            else snprintf(m, sizeof(m), "Loop off");
            app_status(a, m);
        }
        a->drag = D_NONE;
        a->plMoved = 0;
        ui_mark_all(a);
        return;
    }
    int x = in->tx, y = in->ty;
    if (in->tdown) {
        a->drag = D_NONE;
        a->plMoved = 0;
        if (a->plFocus) {
            a->plFocus = 0;
            a->dirtyTop = 1;
        }
        if (y < TITLE_H) {
            if (x >= 54 && x < 83) a->plTool = 0;
            else if (x >= 83 && x < 104) a->plTool = 1;
            else if (x >= 104 && x < 125) {
                a->plTool = 2;
                app_status(a, "Cut: tap a clip where it should split");
            } else if (x >= 125 && x < 155) {
                a->brTarget = 1;
                act_set_view(a, VIEW_BROWSER);
                app_status(a, "Pick a WAV to drop on the playlist");
            } else if (x >= 155 && x < 170) {
                a->plBrushAudio = -1;
                a->plBrush = (a->plBrush + DSFL_PATTERNS - 1) % DSFL_PATTERNS;
            } else if (x >= 240) {
                a->plBrushAudio = -1;
                a->plBrush = (a->plBrush + 1) % DSFL_PATTERNS;
            } else if (x >= 170 && x < 240 && a->plBrushAudio < 0) act_set_pattern(a, a->plBrush);
            ui_mark_all(a);
            return;
        }
        if (y < TRK_Y) {
            int bar = x < HDR_W ? a->plScroll : a->plScroll + (x - HDR_W + BAR_W / 2) / BAR_W;
            if (in->held & KEY_L) {
                app_lock();
                p->loopStart = p->loopEnd = 0;
                app_unlock();
                app_status(a, "Loop off");
                ui_mark_all(a);
                return;
            }
            if (in->held & KEY_R) {
                bar = x < HDR_W ? a->plScroll : a->plScroll + (x - HDR_W) / BAR_W;
                a->drag = D_LOOP;
                a->dragB = bar;
                app_lock();
                p->loopStart = (uint16_t)bar;
                p->loopEnd = (uint16_t)(bar + 1);
                app_unlock();
                ui_mark_all(a);
                return;
            }
            a->drag = D_RULER;
            a->dragB = a->plScroll;
            a->dragC = bar < DSFL_PL_BARS ? bar : DSFL_PL_BARS - 1;
            return;
        }
        if (y >= ROWS_Y1) return;
        int t = row_at(a, y);
        if (x < HDR_W) {
            a->drag = D_HDR;
            a->dragB = a->plRows;
            a->dragC = t;
            return;
        }
        if (t >= DSFL_PL_TRACKS) {
            int li = (t - DSFL_PL_TRACKS) / LANE_U;
            if (li >= lane_n(a)) return;
            AutoLane *l = &p->lane[li];
            int y0 = lane_y(a, li), hit = -1, bd = 99;
            for (int i = 0; i < l->n; i++) {
                int dx = tick_x(a, l->pt[i].t) - x, dy = val_y(l, y0, l->pt[i].v) - y;
                int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                if ((dx < 0 ? -dx : dx) <= 5 && (dy < 0 ? -dy : dy) <= 8 && d < bd) {
                    bd = d;
                    hit = i;
                }
            }
            a->plLane = li;
            a->plPt = hit;
            g_autoHold = (uint8_t)(1u << li);
            if (a->plTool == 1) {
                if (hit >= 0) {
                    app_lock();
                    auto_point_del(l, hit);
                    app_unlock();
                    a->plPt = -1;
                }
                ui_mark_all(a);
                return;
            }
            if (hit >= 0) {
                a->drag = D_APT;
                lane_status(a, li, l->pt[hit].v);
            } else {
                uint32_t tk = x_tick(a, x);
                int v = y_val(l, y0, y);
                app_lock();
                a->plPt = auto_point_put(l, tk, v);
                app_unlock();
                a->drag = D_ADRAW;
                a->dragA = (int)tk;
                a->dragB = (int)tk;
                lane_status(a, li, v);
            }
            ui_mark_all(a);
            return;
        }
        int bar = a->plScroll + (x - HDR_W) / BAR_W;
        a->plCurT = t;
        a->plCurBar = bar;
        if (a->plTool == 1 || (in->held & KEY_L)) {
            a->drag = D_ERASE;
            erase_at(a, x, y);
            ui_mark_all(a);
            return;
        }
        int ci = engine_clip_at(p, t, bar);
        if (a->plTool == 2) {
            if (ci < 0) {
                app_status(a, "Cut: tap inside a clip");
                return;
            }
            int at = a->plScroll + (x - HDR_W + BAR_W / 2) / BAR_W;
            Clip *c = &p->clips[ci];
            if (at <= c->bar) at = c->bar + 1;
            app_lock();
            int ni = engine_clip_split(p, ci, at);
            app_unlock();
            if (ni < 0) app_status(a, "Can't cut there (1-bar clip?)");
            else {
                a->plSel = ni;
                app_status(a, "Clip split");
            }
            ui_mark_all(a);
            return;
        }
        if (ci >= 0 && ci == a->plSel && a->plTool == 0) {
            const Clip *c = &p->clips[ci];
            int ex = bar_x(a, c->bar + engine_clip_bars(p, c));
            if (x >= ex - 7 && x <= ex + 2) {
                a->drag = D_RESIZE;
                a->dragA = ci;
                return;
            }
        }
        if (ci < 0 && a->plSel >= 0 && a->plTool == 0 && p->clips[a->plSel].used && p->clips[a->plSel].track == t) {
            const Clip *c = &p->clips[a->plSel];
            int ex = bar_x(a, c->bar + engine_clip_bars(p, c));
            if (x >= ex - 2 && x <= ex + 4) {
                a->drag = D_RESIZE;
                a->dragA = a->plSel;
                return;
            }
        }
        if (ci >= 0 && (in->held & KEY_R)) {
            pl_duplicate(a, ci);
            ui_mark_all(a);
            return;
        }
        if (ci >= 0) {
            a->plSel = ci;
            pick_up(a, &p->clips[ci]);
            a->drag = D_CLIP;
            a->dragA = ci;
            a->dragB = p->clips[ci].bar;
            a->dragC = p->clips[ci].track;
            a->plGhostDX = a->plGhostDY = 0;
        } else {
            int ni = place_brush(a, t, bar);
            if (ni >= 0) a->plSel = ni;
            else app_status(a, "No room for that clip there");
        }
        ui_mark_all(a);
        return;
    }
    switch (a->drag) {
    case D_HDR: {
        int dy = y - in->startY;
        if (!a->plMoved && dy > -8 && dy < 8) break;
        a->plMoved = 1;
        int r = a->dragB - dy / TRK_H;
        int m = max_rows(a);
        r = r < 0 ? 0 : r > m ? m : r;
        if (r != a->plRows) {
            a->plRows = r;
            ui_mark_all(a);
        }
        break;
    }
    case D_APT:
    case D_ADRAW: {
        if (a->plLane < 0 || a->plLane >= lane_n(a)) break;
        AutoLane *l = &p->lane[a->plLane];
        int y0 = lane_y(a, a->plLane), v = y_val(l, y0, y < y0 ? y0 : y > y0 + LANE_H ? y0 + LANE_H : y);
        uint32_t tk = x_tick(a, x < HDR_W ? HDR_W : x);
        g_autoHold = (uint8_t)(1u << a->plLane);
        app_lock();
        if (a->drag == D_APT) a->plPt = auto_point_move(l, a->plPt, tk, v);
        else if (tk != (uint32_t)a->dragA) {
            auto_clear_between(l, (uint32_t)a->dragA, tk);
            a->plPt = auto_point_put(l, tk, v);
            a->dragA = (int)tk;
        } else if (a->plPt >= 0 && a->plPt < l->n) l->pt[a->plPt].v = (int16_t)v;
        app_unlock();
        lane_status(a, a->plLane, v);
        a->dirtyBot = 1;
        break;
    }
    case D_SCROLL: {
        int sc = a->dragB - (x - in->startX) / BAR_W;
        sc = sc < 0 ? 0 : sc > DSFL_PL_BARS - VIS_BARS ? DSFL_PL_BARS - VIS_BARS : sc;
        if (sc != a->plScroll) {
            a->plScroll = sc;
            ui_mark_all(a);
        }
        break;
    }
    case D_CLIP: {
        int dx = x - in->startX, dy = y - in->startY;
        if (!a->plMoved && dx * dx + dy * dy < 16) break;
        if (dx != a->plGhostDX || dy != a->plGhostDY || !a->plMoved) {
            a->plMoved = 1;
            a->plGhostDX = dx;
            a->plGhostDY = dy;
            a->dirtyBot = 1;
        }
        break;
    }
    case D_ERASE: erase_at(a, x, y); break;
    case D_RESIZE: {
        Clip *c = &p->clips[a->dragA];
        int bars = (x - bar_x(a, c->bar) + BAR_W / 2) / BAR_W;
        if (bars < 1) bars = 1;
        if (bars != engine_clip_bars(p, c)) {
            app_lock();
            int ok = engine_clip_resize(p, a->dragA, bars);
            app_unlock();
            if (ok) a->dirtyBot = a->dirtyTop = 1;
        }
        break;
    }
    case D_RULER: {
        int dx = x - in->startX;
        if (!a->plMoved && dx > -6 && dx < 6) break;
        a->plMoved = 1;
        int sc = a->dragB - dx / BAR_W;
        sc = sc < 0 ? 0 : sc > DSFL_PL_BARS - VIS_BARS ? DSFL_PL_BARS - VIS_BARS : sc;
        if (sc != a->plScroll) {
            a->plScroll = sc;
            ui_mark_all(a);
        }
        break;
    }
    case D_LOOP: {
        int bar = x < HDR_W ? a->plScroll : a->plScroll + (x - HDR_W) / BAR_W;
        int s0 = bar < a->dragB ? bar : a->dragB, e0 = (bar < a->dragB ? a->dragB : bar) + 1;
        if (e0 > DSFL_PL_BARS) e0 = DSFL_PL_BARS;
        if (s0 != p->loopStart || e0 != p->loopEnd) {
            app_lock();
            p->loopStart = (uint16_t)s0;
            p->loopEnd = (uint16_t)e0;
            app_unlock();
            ui_mark_all(a);
        }
        break;
    }
    default: break;
    }
}

void pl_keys(App *a, Input *in)
{
    Project *p = &a->proj;
    if ((in->down & KEY_Y) && !(in->held & (KEY_L | KEY_R)) && a->plLane >= 0 && a->plLane < lane_n(a) && a->plPt >= 0) {
        AutoLane *l = &p->lane[a->plLane];
        if (a->plPt < l->n) {
            app_lock();
            auto_point_del(l, a->plPt);
            app_unlock();
            a->plPt = l->n ? (a->plPt > 0 ? a->plPt - 1 : 0) : -1;
            app_status(a, "Point deleted");
            ui_mark_all(a);
        }
        in->down &= ~KEY_Y;
    }
    if (in->down & KEY_X) {
        a->plFocus = (a->plFocus + 1) % 3;
        ui_mark_all(a);
    }
    if (a->plFocus) {
        int d = ((in->rep & KEY_UP) ? 1 : 0) - ((in->rep & KEY_DOWN) ? 1 : 0);
        int big = (in->held & KEY_R) != 0;
        if (in->rep & KEY_RIGHT) d += 10;
        if (in->rep & KEY_LEFT) d -= 10;
        if (d) {
            if (a->plFocus == 1) p->bpm = (uint16_t)engine_clamp_bpm(p->bpm + d * (big ? 10 : 1));
            else param_set(a, P_SWING, p->swing + d * (big ? 10 : 1));
            ui_mark_all(a);
        }
        if (in->down & KEY_B) {
            a->plFocus = 0;
            ui_mark_all(a);
        }
        return;
    }
    if (in->held & KEY_Y) {
        if (in->rep & KEY_UP) {
            a->plBrushAudio = -1;
            a->plBrush = (a->plBrush + 1) % DSFL_PATTERNS;
            ui_mark_all(a);
        }
        if (in->rep & KEY_DOWN) {
            a->plBrushAudio = -1;
            a->plBrush = (a->plBrush + DSFL_PATTERNS - 1) % DSFL_PATTERNS;
            ui_mark_all(a);
        }
    } else if (in->rep & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) {
        int step = (in->held & KEY_R) ? 4 : 1;
        if (in->rep & KEY_UP) a->plCurT = (a->plCurT + DSFL_PL_TRACKS - 1) % DSFL_PL_TRACKS;
        if (in->rep & KEY_DOWN) a->plCurT = (a->plCurT + 1) % DSFL_PL_TRACKS;
        if (in->rep & KEY_LEFT) a->plCurBar = a->plCurBar - step < 0 ? 0 : a->plCurBar - step;
        if (in->rep & KEY_RIGHT) a->plCurBar = a->plCurBar + step >= DSFL_PL_BARS ? DSFL_PL_BARS - 1 : a->plCurBar + step;
        if (a->plCurBar < a->plScroll) a->plScroll = a->plCurBar;
        if (a->plCurBar >= a->plScroll + VIS_BARS) a->plScroll = a->plCurBar - VIS_BARS + 1;
        if (a->plCurT < a->plRows) a->plRows = a->plCurT;
        if (a->plCurT >= a->plRows + VIS_ROWS) a->plRows = a->plCurT - VIS_ROWS + 1;
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        a->plSel = ci;
        ui_mark_all(a);
    }
    if ((in->down & KEY_A) && (in->held & KEY_L)) {
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        if (ci < 0) ci = a->plSel;
        if (ci >= 0) {
            pl_duplicate(a, ci);
            ui_mark_all(a);
        }
        return;
    }
    if (in->down & KEY_A) {
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        if (ci >= 0) {
            pick_up(a, &p->clips[ci]);
            if (a->plBrushAudio < 0) act_set_pattern(a, a->plBrush);
            a->plSel = ci;
        } else {
            int ni = place_brush(a, a->plCurT, a->plCurBar);
            if (ni >= 0) {
                a->plSel = ni;
                a->plCurBar += brush_bars(a);
                if (a->plCurBar >= DSFL_PL_BARS) a->plCurBar = DSFL_PL_BARS - 1;
            } else app_status(a, "No room for that clip there");
            if (a->plCurBar >= a->plScroll + VIS_BARS) a->plScroll = a->plCurBar - VIS_BARS + 1;
        }
        ui_mark_all(a);
    }
    if (in->down & KEY_B) {
        int ci = engine_clip_at(p, a->plCurT, a->plCurBar);
        if (ci < 0) ci = a->plSel;
        if (ci >= 0) {
            app_lock();
            engine_clip_remove(p, ci);
            app_unlock();
            a->plSel = -1;
            ui_mark_all(a);
        }
    }
    if (a->tr.playing && p->songMode && a->drag == D_NONE) {
        if (a->tr.bar < a->plScroll || a->tr.bar >= a->plScroll + VIS_BARS) {
            a->plScroll = a->tr.bar;
            a->dirtyBot = 1;
        }
    }
}
