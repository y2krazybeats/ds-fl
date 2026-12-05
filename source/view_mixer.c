#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "audio_ds.h"
#include <math.h>
#include "ui.h"

#define STRIP_W SX(28)
#define STRIP_X0 2
#define SO ((STRIP_W - 28) / 2) // the strip's widgets are 28 px wide: centred in wider strips
#define NAME_Y (TITLE_H + 2)
#define KNOB_Y (TITLE_H + SY(30))
#define FADER_Y0 (TITLE_H + SY(41))
#define FADER_Y1 (TITLE_H + SY(118))
#define VAL_Y (TITLE_H + SY(120))
#define FXR_Y (TITLE_H + SY(133))
#define LED_Y (TITLE_H + SY(150))

enum { D_NONE, D_FADER, D_PAN };

static int fader_y(int vol) { return FADER_Y1 - vol * (FADER_Y1 - FADER_Y0) / 127; }

static void draw_strip(App *a, Surf *s, int k)
{
    Project *p = &a->proj;
    char b[16];
    MixTrack *m = &p->mix[k];
    int x = STRIP_X0 + k * STRIP_W, sel = k == a->mixSel;
    gfx_grad(s, x, TITLE_H, STRIP_W - 1, DOCK_Y - TITLE_H, sel ? HEXC(0x4E5A62) : HEXC(0x434D54), sel ? HEXC(0x3F4950) : HEXC(0x353E44));
    gfx_vline(s, x + STRIP_W - 1, TITLE_H, DOCK_Y - TITLE_H, C_BORDER);
    if (sel) gfx_hline(s, x, TITLE_H, STRIP_W - 1, C_ACCENT);
    if (k == 0) gfx_vline(s, x + STRIP_W - 2, TITLE_H, DOCK_Y - TITLE_H, HEXC(0x1E2427));

    char nm[5] = "Mstr", num[4] = "M";
    if (k) {
        int j = 0;
        for (const char *q = m->name; *q && j < 4; q++)
            if (*q != ' ') nm[j++] = *q;
        nm[j] = 0;
        if (!strncmp(m->name, "Ins", 3)) snprintf(nm, sizeof(nm), "Ins");
        snprintf(num, sizeof(num), "%d", k);
    }
    gfx_text_c(s, F_SMALL, x, STRIP_W - 1, NAME_Y - 1, num, sel ? C_ACCENT : HEXC(0x7D888F));
    gfx_text_c(s, F_SMALL, x, STRIP_W - 1, NAME_Y + 9, nm, sel ? HEXC(0xFFFFFF) : C_TEXT);
    int xi = x + SO;
    if (k) gfx_knob(s, xi + 13, KNOB_Y, 5, m->pan, -64, 63, 1, 0);
    else gfx_text_c(s, F_SMALL, x, STRIP_W - 1, KNOB_Y - 4, "OUT", C_TEXT_DIM);

    int pl = a->peaks[k][0] * 100 / 32767, pr = a->peaks[k][1] * 100 / 32767;
    gfx_meter(s, xi + 3, FADER_Y0, 3, FADER_Y1 - FADER_Y0 + 4, pl);
    gfx_meter(s, xi + 7, FADER_Y0, 3, FADER_Y1 - FADER_Y0 + 4, pr);
    gfx_fill(s, xi + 17, FADER_Y0 + 2, 2, FADER_Y1 - FADER_Y0, C_BORDER);
    for (int t = 0; t <= 4; t++) gfx_hline(s, xi + 14, FADER_Y0 + 2 + t * (FADER_Y1 - FADER_Y0) / 4, 2, HEXC(0x5E6A72));
    int fy = fader_y(m->vol);
    gfx_round(s, xi + 12, fy, 12, 7, C_BORDER);
    gfx_grad(s, xi + 13, fy + 1, 10, 5, HEXC(0xC9D0D5), HEXC(0x8E989F));
    gfx_hline(s, xi + 13, fy + 3, 10, HEXC(0x4A545B));

    sprintf(b, "%d", m->vol);
    gfx_text_c(s, F_SMALL, x, STRIP_W - 1, VAL_Y, b, C_TEXT_DIM);
    if (k) {
        static const char *fxn[3] = { "E", "D", "R" };
        static const uint32_t col[3] = { 0xF0A23C, 0x5AB4E6, 0x7CC86A };
        int on[3] = { m->eq[0] || m->eq[1] || m->eq[2], m->send > 0, m->rev > 0 };
        for (int i = 0; i < 3; i++) {
            int px = x + (STRIP_W - 1 - 25) / 2 + i * 9;
            Col c = HEXC(col[i]);
            gfx_round(s, px, FXR_Y, 7, 11, on[i] ? c : HEXC(0x46525A));
            if (!on[i]) gfx_round(s, px + 1, FXR_Y + 1, 5, 9, HEXC(0x2A3237));
            gfx_text_c(s, F_SMALL, px, 7, FXR_Y, fxn[i], on[i] ? HEXC(0x1A1F22) : C_TEXT_DIM);
        }
    } else gfx_text_c(s, F_SMALL, x, STRIP_W - 1, FXR_Y, "FX", C_TEXT_DIM);
    gfx_led(s, xi + 13, LED_Y, 1, m->mute ? HEXC(0x7D868C) : (m->solo ? C_ACCENT : C_GREEN));
}

void mixer_draw(App *a, Surf *s)
{
    ui_titlebar(s, "Mixer", a->proj.mix[a->mixSel].name);
    for (int k = 0; k <= DSFL_MIX_INSERTS; k++) draw_strip(a, s, k);
    a->mixStrips = 0;
    a->mixMeters = 0;
}

int mixer_partial(App *a, Surf *s)
{
    int any = 0;
    for (int k = 0; k <= DSFL_MIX_INSERTS; k++)
        if (a->mixStrips & (1u << k)) {
            draw_strip(a, s, k);
            any = 1;
            ui_rows(s, TITLE_H, DOCK_Y);
        }
    if (a->mixMeters) {
        ui_rows(s, FADER_Y0, FADER_Y1 + 4);
        for (int k = 0; k <= DSFL_MIX_INSERTS; k++) {
            if (a->mixStrips & (1u << k)) continue;
            int x = STRIP_X0 + k * STRIP_W + SO;
            gfx_meter(s, x + 3, FADER_Y0, 3, FADER_Y1 - FADER_Y0 + 4, a->peaks[k][0] * 100 / 32767);
            gfx_meter(s, x + 7, FADER_Y0, 3, FADER_Y1 - FADER_Y0 + 4, a->peaks[k][1] * 100 / 32767);
        }
        any = 1;
    }
    a->mixStrips = 0;
    a->mixMeters = 0;
    return any;
}

static void draw_clip_curve(App *a, Surf *s, int x, int y, int w, int h)
{
    Project *p = &a->proj;
    ui_panel(s, x, y, w, h);
    int ix = x + 2, iw = w - 4, by = y + h - 3, ih = h - 5;
    gfx_line(s, ix, by, ix + iw - 1, by - ih, HEXC(0x3C474E));
    int T = p->clipThresh;
    int px = -1, py = -1;
    for (int i = 0; i < iw; i++) {
        int in = i * 200 / (iw - 1);
        int out;
        if (in <= T) out = in;
        else {
            int z = (in - T) * 1000 / (100 - T + 1);
            long zz = (long)z * z;
            int sh = (int)((long)z * (27000000L + zz) / (27000000L + 9 * zz));
            if (z > 3000) sh = 1000;
            out = T + (100 - T) * sh / 1000;
        }
        out = out * p->clipPost / 100;
        int yy = by - out * ih / 200;
        int xx = ix + i;
        if (px >= 0) gfx_line(s, px, py, xx, yy, C_ACCENT);
        px = xx;
        py = yy;
    }
    int ty = by - T * ih / 200;
    for (int i = ix; i < ix + iw; i += 3) gfx_pixel_blend(s, i, ty, C_TEXT_DIM, 8);
}

static void draw_eq_curve(Surf *s, const MixTrack *m, int x, int y, int w, int h)
{
    static int16_t wl[256], wh[256];
    static int ready;
    if (!ready) {
        for (int i = 0; i < 256; i++) {
            double f = 30.0 * pow(16000.0 / 30.0, i / 255.0);
            double l = 1.0 / (1.0 + (f / 250) * (f / 250)), hh = (f / 2500) * (f / 2500);
            hh = hh / (1 + hh);
            wl[i] = (int16_t)(l * 4096);
            wh[i] = (int16_t)(hh * 4096);
        }
        ready = 1;
    }
    ui_panel(s, x, y, w, h);
    int mid = y + h / 2;
    gfx_hline(s, x + 1, mid, w - 2, HEXC(0x3A464D));
    static const int fr[3] = { 100, 1000, 10000 };
    for (int k = 0; k < 3; k++) {
        int i = (int)(255.0 * log(fr[k] / 30.0) / log(16000.0 / 30.0));
        gfx_vline(s, x + 1 + i * (w - 3) / 255, y + 1, h - 2, HEXC(0x2E383E));
    }
    int px = -1, py = 0;
    for (int xx = 0; xx < w - 2; xx++) {
        int i = xx * 255 / (w - 3);
        int wm = 4096 - wl[i] - wh[i];
        if (wm < 0) wm = 0;
        int db4096 = m->eq[0] * wl[i] + m->eq[1] * wm + m->eq[2] * wh[i];
        int yy = mid - (int)((long)db4096 * (h / 2 - 2) / (12L * 4096));
        if (px >= 0) gfx_line(s, px, py, x + 1 + xx, yy, C_ACCENT);
        px = x + 1 + xx;
        py = yy;
    }
}

void mixer_top(App *a, Surf *s)
{
    Project *p = &a->proj;
    char t[40];
    int prm[MAX_VIEW_PARAMS], n = view_params(a, prm), w = (COL_W - GAP) / 2, rx = COL_X + w + GAP;
    if (a->mixSel == 0) {
        ui_topwin(s, "Master", "Clipper  Reverb  Delay");
        draw_clip_curve(a, s, COL_X, TOP_Y0, w, TOP_DISP_H);
        ui_panel(s, rx, TOP_Y0, w, TOP_DISP_H);
        int pl = a->peaks[0][0] * 100 / 32767, pr = a->peaks[0][1] * 100 / 32767, mx = rx + w / 2;
        gfx_meter(s, mx - 9, TOP_Y0 + 4, 7, TOP_DISP_H - 21, pl);
        gfx_meter(s, mx + 2, TOP_Y0 + 4, 7, TOP_DISP_H - 21, pr);
        gfx_text_c(s, F_SMALL, rx, w, TOP_Y0 + TOP_DISP_H - 14, a->clipLed ? "CLIP" : "OUT", a->clipLed ? C_REC : C_TEXT);
        ui_group(s, TOP_INFO_Y, 7, 0, 1, "OUT");
        ui_group(s, TOP_INFO_Y, 7, 1, 2, "CLIPPER");
        ui_group(s, TOP_INFO_Y, 7, 3, 2, "REVERB");
        ui_group(s, TOP_INFO_Y, 7, 5, 2, "DELAY");
        static const char *const lab[7] = { "VOL", "THRES", "POST", "SIZE", "DAMP", "TIME", "FDBK" };
        ui_top_knobs(a, s, prm, lab, n, 7);
        return;
    }
    MixTrack *m = &p->mix[a->mixSel];
    snprintf(t, sizeof(t), "Insert %d", a->mixSel);
    ui_topwin(s, m->name, t);
    draw_eq_curve(s, m, COL_X, TOP_Y0, w, TOP_DISP_H);
    ui_panel(s, rx, TOP_Y0, w, TOP_DISP_H);
    ParamInfo pi;
    param_info(a, P_MIX_DUCK, &pi);
    snprintf(t, sizeof(t), "Ducked by %s", m->duckSrc ? pi.text : "nothing");
    gfx_text_fit(s, F_SMALL, rx + 4, TOP_Y0 + 1, w - 8, t, m->duckSrc ? C_ACCENT : C_TEXT);
    gfx_hline(s, rx + 3, TOP_Y0 + 13, w - 6, HEXC(0x3A464D));
    int k = 0;
    for (int c = 0; c < p->numChannels && k < 4; c++)
        if (p->ch[c].mixTrack == a->mixSel) {
            gfx_text_fit(s, F_SMALL, rx + 4, TOP_Y0 + 15 + k * 11, w - 8, p->ch[c].name, C_TEXT);
            k++;
        }
    if (!k) gfx_text_fit(s, F_SMALL, rx + 4, TOP_Y0 + 15, w - 8, "No channels here yet", C_TEXT);
    static const char *const lab[10] = { "VOL", "PAN", "LOW", "MID", "HIGH", "DELAY", "VERB", "DUCK", "AMT", "REL" };
    if (ui_top_page(a, prm, n, 5) == 0) {
        ui_group(s, TOP_INFO_Y, 5, 0, 2, "MIX");
        ui_group(s, TOP_INFO_Y, 5, 2, 3, "EQ");
    } else {
        ui_group(s, TOP_INFO_Y, 5, 0, 2, "SENDS");
        ui_group(s, TOP_INFO_Y, 5, 2, 3, "SIDECHAIN");
    }
    ui_top_knobs(a, s, prm, lab, n, 5);
}

void mixer_touch(App *a, Input *in)
{
    Project *p = &a->proj;
    if (in->tup) {
        a->drag = D_NONE;
        return;
    }
    if (in->tdown) {
        a->drag = D_NONE;
        if (in->ty < TITLE_H || in->tx < STRIP_X0) return;
        int k = (in->tx - STRIP_X0) / STRIP_W;
        if (k > DSFL_MIX_INSERTS) return;
        if (k != a->mixSel) {
            a->mixSel = k;
            ui_mark_all(a);
        }
        if (in->ty >= LED_Y - 6) {
            if (in->held & KEY_L) p->mix[k].solo ^= 1;
            else p->mix[k].mute ^= 1;
            ui_mark_all(a);
        } else if (in->ty >= FXR_Y - 1 && in->ty < FXR_Y + 12) {
            int i = (in->tx - STRIP_X0 - k * STRIP_W - SO - 2) / 8;
            static const int prm[3] = { P_EQ_LO, P_MIX_SEND, P_MIX_REV };
            a->param = k ? prm[i < 0 ? 0 : i > 2 ? 2 : i] : P_CLIP_THRES;
            a->tweak = 1;
            ui_mark_all(a);
        } else if (in->ty >= FADER_Y0 - 4) {
            a->drag = D_FADER;
            a->dragA = k;
        } else if (in->ty >= KNOB_Y - 7 && k) {
            a->drag = D_PAN;
            a->dragA = k;
            a->dragB = p->mix[k].pan;
        }
    }
    if (a->drag == D_FADER) {
        int v = (FADER_Y1 + 3 - in->ty) * 127 / (FADER_Y1 - FADER_Y0);
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if (v != p->mix[a->dragA].vol) {
            p->mix[a->dragA].vol = (uint8_t)v;
            a->mixStrips |= 1u << a->dragA;
            a->dirtyTop = 1;
        }
    } else if (a->drag == D_PAN) {
        int v = a->dragB - (in->ty - in->startY) * 2;
        v = v < -64 ? -64 : v > 63 ? 63 : v;
        if (v != p->mix[a->dragA].pan) {
            p->mix[a->dragA].pan = (int8_t)v;
            a->mixStrips |= 1u << a->dragA;
            a->dirtyTop = 1;
        }
    }
}

void mixer_keys(App *a, Input *in)
{
    if (in->rep & KEY_UP) {
        a->mixSel = (a->mixSel + DSFL_MIX_INSERTS) % (DSFL_MIX_INSERTS + 1);
        ui_mark_all(a);
    }
    if (in->rep & KEY_DOWN) {
        a->mixSel = (a->mixSel + 1) % (DSFL_MIX_INSERTS + 1);
        ui_mark_all(a);
    }
}
