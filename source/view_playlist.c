#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "audio_ds.h"

#define RULER_Y TITLE_H
#define RULER_H SY(11)
#define TRK_Y (RULER_Y + RULER_H)
#define TRK_H SY(18)
#define HDR_W SX(40)
#define BAR_W SX(19)
#define VIS_BARS ((LW - HDR_W) / BAR_W)
#define TB ((TITLE_H - 16) / 2) // title-bar buttons: y offset (0 on the DS)

enum { D_NONE, D_SCROLL, D_CLIP, D_ERASE, D_RESIZE, D_RULER, D_LOOP };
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

static int brush_bars(App *a) { return a->plBrushAudio >= 0 ? audio_bars(a, a->plBrushAudio) : engine_pattern_bars(&a->proj, a->plBrush); }

static int place_brush(App *a, int t, int bar)
{
    Project *p = &a->proj;
    app_lock();
    int ni = a->plBrushAudio >= 0 ? engine_clip_add_audio(p, t, bar, a->plBrushAudio, audio_bars(a, a->plBrushAudio))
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
    int t = TB + 1, bx = SX(170), bw = s->w - 16 - bx;
    ui_button(s, SX(56), t, SX(83) - 1 - SX(56), 13, "Draw", a->plTool == 0);
    ui_button(s, SX(83), t, SX(104) - 1 - SX(83), 13, "Del", a->plTool == 1);
    ui_button(s, SX(104), t, SX(125) - 1 - SX(104), 13, "Cut", a->plTool == 2);
    ui_button(s, SX(125), t, SX(156) - 1 - SX(125), 13, "+Wav", 0);

    int au = a->plBrushAudio >= 0;
    Col bc = au ? C_AUDIO : PAT_COL(p->pat[a->plBrush].color);
    ui_button(s, SX(156), t, 13, 13, NULL, 0);
    gfx_tri(s, SX(156) + 4, t + 3, 4, 6, 1, C_TEXT);
    gfx_round(s, bx, t, bw, 13, C_BORDER);
    gfx_fill(s, bx + 1, t + 1, bw - 2, 11, bc);
    if (au) {
        for (int i = 0; i < 7; i++) gfx_vline(s, bx + 4 + i * 2, t + 6 - (i * 5 % 4), 1 + (i * 5 % 4) * 2, ui_ink(bc));
    }
    {
        char bn[16];
        gfx_text(s, F_SMALL, bx + (au ? 20 : 4), t,
                ui_fit_name(au ? p->ch[a->plBrushAudio].name : p->pat[a->plBrush].name, bw - (au ? 22 : 8), bn, sizeof(bn)), ui_ink(bc));
    }
    ui_button(s, s->w - 15, t, 13, 13, NULL, 0);
    gfx_tri(s, s->w - 10, t + 3, 4, 6, 0, C_TEXT);

    gfx_grad(s, 0, RULER_Y, s->w, RULER_H, HEXC(0x2C3439), HEXC(0x252C30));
    gfx_hline(s, 0, RULER_Y + RULER_H - 1, s->w, C_BORDER);
    for (int i = 0; i < VIS_BARS; i++) {
        int bar = a->plScroll + i, x = bar_x(a, bar);
        sprintf(b, "%d", bar + 1);
        if (x + 2 + gfx_text_w(F_SMALL, b) < s->w && (bar < 99 || bar % 2 == 0))
            gfx_text(s, F_SMALL, x + 3, RULER_Y + RULER_H - 13, b, (bar % 4 == 0) ? C_TEXT : C_TEXT_DIM);
        gfx_vline(s, x, RULER_Y + 3, RULER_H - 4, HEXC(0x55626A));
    }
    int songBars = engine_song_bars(p);
    if (songBars > a->plScroll && songBars < a->plScroll + VIS_BARS)
        gfx_tri(s, bar_x(a, songBars) - 3, RULER_Y + RULER_H - 5, 6, 4, 2, C_TEXT_DIM);
    int loop = p->loopEnd > p->loopStart;
    if (loop) {
        int x0 = bar_x(a, p->loopStart), x1 = bar_x(a, p->loopEnd);
        if (x0 < HDR_W) x0 = HDR_W;
        if (x1 > s->w) x1 = s->w;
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

    for (int t = 0; t < DSFL_PL_TRACKS; t++) {
        int y = TRK_Y + t * TRK_H;
        gfx_fill(s, HDR_W, y, s->w - HDR_W, TRK_H, (t & 1) ? C_PL_BG2 : C_PL_BG);
        for (int i = 0; i <= VIS_BARS; i++) {
            int bar = a->plScroll + i, x = bar_x(a, bar);
            if (x < s->w) gfx_vline(s, x, y, TRK_H, bar % 4 == 0 ? HEXC(0x55626A) : HEXC(0x434E55));
        }
        gfx_hline(s, HDR_W, y + TRK_H - 1, s->w - HDR_W, HEXC(0x2C3439));
        int muted = (p->plMute >> t) & 1;
        gfx_grad(s, 0, y, HDR_W, TRK_H, HEXC(0x4A555D), HEXC(0x3E484F));
        gfx_hline(s, 0, y + TRK_H - 1, HDR_W, C_BORDER);
        gfx_vline(s, HDR_W - 1, y, TRK_H, C_BORDER);
        gfx_led(s, 6, y + TRK_H / 2, 1, muted ? HEXC(0x7D868C) : C_GREEN);
        track_name(a, t, b, sizeof(b));
        gfx_text(s, F_SMALL, 12, y + (TRK_H - 12) / 2, b, muted ? C_TEXT_DIM : C_TEXT);
        if (muted) gfx_blend(s, HDR_W, y, s->w - HDR_W, TRK_H - 1, HEXC(0x000000), 5);
    }
    if (loop) {
        for (int k = 0; k < 2; k++) {
            int x = bar_x(a, k ? p->loopEnd : p->loopStart);
            if (x >= HDR_W && x < s->w) gfx_vline(s, x, TRK_Y, DSFL_PL_TRACKS * TRK_H, HEXC(0x7DD34F));
        }
    }

    for (int i = 0; i < DSFL_MAX_CLIPS; i++) {
        const Clip *c = &p->clips[i];
        if (!c->used) continue;
        int bars = engine_clip_bars(p, c);
        if (c->bar + bars <= a->plScroll || c->bar >= a->plScroll + VIS_BARS) continue;
        int x = bar_x(a, c->bar), w = bars * BAR_W - 1, y = TRK_Y + c->track * TRK_H + 1;
        int barOff = 0;
        if (x < HDR_W) {
            barOff = (HDR_W - x) / BAR_W;
            x += barOff * BAR_W;
            w -= barOff * BAR_W;
            bars -= barOff;
        }
        if (x + w > s->w) w = s->w - x;
        int cau = (c->flags & CLIP_AUDIO) != 0;
        Col pc = cau ? C_AUDIO : PAT_COL(p->pat[c->pat].color);
        gfx_round(s, x, y, w, TRK_H - 2, gfx_mix(pc, C_BORDER, 9));
        gfx_fill(s, x + 1, y + 1, w - 2, TRK_H - 4, gfx_mix(pc, HEXC(0x1A1F22), 8));
        gfx_fill(s, x + 1, y + 1, w - 2, 6, pc);
        if (w >= 14) {
            char cn[16];
            gfx_text(s, F_SMALL, x + 2, y - 2, ui_fit_name(cau ? p->ch[c->pat].name : p->pat[c->pat].name, w - 4, cn, sizeof(cn)),
                    HEXC(0xFFFFFF));
        }
        if (cau) {
            const int8_t *wv = audio_wave(c->pat);
            int full = audio_bars(a, c->pat) * BAR_W - 1, off = (barOff + c->off) * BAR_W, mid = y + TRK_H - 7;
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

    if (a->plCurBar >= a->plScroll && a->plCurBar < a->plScroll + VIS_BARS) {
        int x = bar_x(a, a->plCurBar), y = TRK_Y + a->plCurT * TRK_H;
        Col cc = a->plFocus == 0 ? (a->plTool ? HEXC(0xE0605A) : HEXC(0xFFFFFF)) : HEXC(0x7D868C);
        gfx_rect(s, x, y, BAR_W + 1, TRK_H, cc);
        gfx_fill(s, x, y, 3, 3, cc);
    }

    if (a->drag == D_CLIP && a->plMoved && a->dragA >= 0) {
        const Clip *c = &p->clips[a->dragA];
        int bars = engine_clip_bars(p, c), w = bars * BAR_W - 1;
        int nb, nt;
        pl_drop_target(a, &nb, &nt);
        int tx = bar_x(a, nb), ty = TRK_Y + nt * TRK_H + 1;
        gfx_round_rect(s, tx, ty, w, TRK_H - 2, HEXC(0xFFFFFF));
        int gx = bar_x(a, a->dragB) + a->plGhostDX, gy = TRK_Y + a->dragC * TRK_H + 1 + a->plGhostDY;
        if (gy < TRK_Y) gy = TRK_Y;
        if (gy > TRK_Y + (DSFL_PL_TRACKS - 1) * TRK_H + 1) gy = TRK_Y + (DSFL_PL_TRACKS - 1) * TRK_H + 1;
        int cx0 = gx < HDR_W ? HDR_W : gx, cx1 = gx + w > s->w ? s->w : gx + w;
        if (cx1 > cx0) {
            Col pc = (c->flags & CLIP_AUDIO) ? C_AUDIO : PAT_COL(p->pat[c->pat].color);
            gfx_blend(s, cx0, gy, cx1 - cx0, TRK_H - 2, pc, 9);
            gfx_fill(s, cx0, gy, cx1 - cx0, 5, pc);
            gfx_rect(s, cx0, gy, cx1 - cx0, TRK_H - 2, gfx_mix(pc, HEXC(0xFFFFFF), 6));
            char cn[16];
            gfx_text(s, F_SMALL, cx0 + 2, gy - 2,
                    ui_fit_name((c->flags & CLIP_AUDIO) ? p->ch[c->pat].name : p->pat[c->pat].name, cx1 - cx0 - 4, cn, sizeof(cn)),
                    HEXC(0xFFFFFF));
        }
    }

    gfx_fill(s, 0, TRK_Y + DSFL_PL_TRACKS * TRK_H, s->w, DOCK_Y - (TRK_Y + DSFL_PL_TRACKS * TRK_H), C_WIN_DARK);
}

void pl_head(App *a, Surf *s)
{
    if (!a->tr.playing || !a->proj.songMode) return;
    int x = bar_x(a, a->tr.bar) + (a->tr.step % 16) * BAR_W / 16;
    if (x < HDR_W || x >= s->w) return;
    gfx_vline(s, x, TRK_Y, DSFL_PL_TRACKS * TRK_H, C_ACCENT);
    gfx_tri(s, x - 3, RULER_Y + 1, 7, 5, 2, C_ACCENT);
    ui_ov_rect(x - 3, RULER_Y + 1, 7, TRK_Y + DSFL_PL_TRACKS * TRK_H - RULER_Y - 1);
}

#define OV_X TX(9)
#define OV_Y (TOP_WY + 17)
#define OV_W (TW - 2 * OV_X)
#define OV_H SY(84)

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
    ui_window(s, TOP_WX, TOP_WY, TOP_WW, TOP_WH, t);
    const char *mode = p->songMode ? "SONG" : "PAT";
    int mw = gfx_text_w(F_SMALL, mode) + 8;
    gfx_round(s, TW - 8 - mw, TOP_WY + 2, mw, 10, p->songMode ? C_ACCENT : HEXC(0x56626A));
    gfx_text(s, F_SMALL, TW - 4 - mw, TOP_WY + 1, mode, p->songMode ? HEXC(0x1A1F22) : C_TEXT);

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

    int ty = OV_Y + OV_H + 6, tw = (OV_W - 10) / 3, th2 = SY(38);
    for (int k = 0; k < 3; k++) {
        int tx = OV_X + k * (tw + 5), foc = a->plFocus == k + 1 && k < 2;
        gfx_round(s, tx, ty, tw, th2, foc ? C_ACCENT : C_BORDER);
        Col bg = k < 2 ? C_LCD_BG : (a->plBrushAudio >= 0 ? C_AUDIO : PAT_COL(p->pat[a->plBrush].color));
        gfx_fill(s, tx + 1, ty + 1, tw - 2, th2 - 2, bg);
        static const char *lab[3] = { "TEMPO", "SWING", "BRUSH" };
        gfx_text(s, F_SMALL, tx + 5, ty + 1, lab[k], k < 2 ? (foc ? C_ACCENT : C_TEXT_DIM) : gfx_mix(ui_ink(bg), bg, 5));
        if (k == 0) snprintf(t, sizeof(t), "%d", p->bpm);
        else if (k == 1) snprintf(t, sizeof(t), "%d%%", p->swing);
        if (k < 2) gfx_text_c(s, F_TITLE, tx, tw, ty + th2 / 2 - 5, t, foc ? HEXC(0xFFC27A) : C_ACCENT);
        else {
            char nm[16];
            gfx_text_c(s, F_BODY, tx, tw, ty + th2 / 2 - 2,
                    ui_fit_name(a->plBrushAudio >= 0 ? p->ch[a->plBrushAudio].name : p->pat[a->plBrush].name, tw - 8, nm, sizeof(nm)),
                    ui_ink(bg));
        }
        if (foc) {
            gfx_tri(s, tx + tw - 12, ty + th2 / 2 - 4, 7, 4, 3, C_ACCENT);
            gfx_tri(s, tx + tw - 12, ty + th2 / 2 + 7, 7, 4, 2, C_ACCENT);
        }
    }
}

static void erase_at(App *a, int x, int y)
{
    Project *p = &a->proj;
    if (x < HDR_W || y < TRK_Y) return;
    int t = (y - TRK_Y) / TRK_H;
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
            if (x >= SX(56) - 2 && x < SX(83)) a->plTool = 0;
            else if (x >= SX(83) && x < SX(104)) a->plTool = 1;
            else if (x >= SX(104) && x < SX(125)) {
                a->plTool = 2;
                app_status(a, "Cut: tap a clip where it should split");
            } else if (x >= SX(125) && x < SX(156) - 1) {
                a->brTarget = 1;
                act_set_view(a, VIEW_BROWSER);
                app_status(a, "Pick a WAV to drop on the playlist");
            } else if (x >= SX(156) - 1 && x < SX(170)) {
                a->plBrushAudio = -1;
                a->plBrush = (a->plBrush + DSFL_PATTERNS - 1) % DSFL_PATTERNS;
            } else if (x >= LW - 16) {
                a->plBrushAudio = -1;
                a->plBrush = (a->plBrush + 1) % DSFL_PATTERNS;
            } else if (x >= SX(170) && x < LW - 16 && a->plBrushAudio < 0) act_set_pattern(a, a->plBrush);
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
        int t = (y - TRK_Y) / TRK_H;
        if (t >= DSFL_PL_TRACKS) return;
        if (x < HDR_W) {
            if (in->held & KEY_L) p->plMute = (uint8_t)(p->plMute == (uint8_t)(0xFFu ^ (1u << t)) ? 0 : (0xFFu ^ (1u << t)));
            else p->plMute ^= (uint8_t)(1u << t);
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
            else {
                int sw = p->swing + d * (big ? 10 : 1);
                p->swing = (uint8_t)(sw < 0 ? 0 : sw > 100 ? 100 : sw);
            }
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
