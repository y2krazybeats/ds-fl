#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "syrum_host.h"
#include "audio_ds.h"
#include "instr.h"
#include "ui.h"

#define ROW_Y0 19
#define AREA_H 152
static int s_rowH = 19, s_rows = 8;
#define ROW_H s_rowH
#define ROWS s_rows
#define OY ((ROW_H - 19) / 2)
#define CELL_H (ROW_H - 4)
static void layout(const App *a)
{
    int n = a->proj.numChannels + (a->proj.numChannels < DSFL_CHANNELS ? 1 : 0);
    if (n >= 8) {
        s_rowH = 19;
        s_rows = 8;
        return;
    }
    s_rowH = AREA_H / (n < 6 ? 6 : n);
    if (s_rowH > 25) s_rowH = 25;
    s_rows = n;
}
#define LED_CX 7
#define VOL_CX 22
#define FX_X 31
#define FX_W 14
#define BTN_X 47
#define BTN_W 56
#define STEP_X 105
#define STEP_W 9
#define SEL_X 250

#define C_LED_OFF HEXC(0x7D868C)

enum { D_NONE, D_PAINT, D_VOL, D_SCROLL, D_GRAPH, D_BTN, D_SWING };

static Pattern *cur_pat(App *a) { return &a->proj.pat[a->proj.curPat]; }
static int pages(App *a) { return (cur_pat(a)->lenSteps + 15) / 16; }
static void draw_step_editor(App *a, Surf *s);
static App *s_app;
static Col row_bg(int r)
{
    if (s_app && s_app->rackScroll + r == s_app->sel) return HEXC(0x46535B);
    return (r & 1) ? HEXC(0x313A40) : C_WIN;
}
static int head_col(App *a) { return (a->tr.playing && a->tr.step / 16 == a->rackPage) ? a->tr.step % 16 : -1; }

static void draw_step(Surf *s, int x, int y, int on, int vel, int group, int head, int disabled)
{
    if (disabled) {
        gfx_round(s, x, y, STEP_W - 1, CELL_H, HEXC(0x2E363B));
        return;
    }
    Col top, bot;
    if (on) {
        Col off = group ? C_STEP_B : C_STEP_A;
        int dim = (127 - vel) * 9 / 127;
        top = gfx_mix(C_STEP_ON, off, dim);
        bot = gfx_mix(C_STEP_ON_DK, off, dim);
    } else {
        top = group ? C_STEP_B : C_STEP_A;
        bot = group ? C_STEP_B_DK : C_STEP_A_DK;
    }
    gfx_round(s, x, y, STEP_W - 1, CELL_H, C_BORDER);
    gfx_grad(s, x + 1, y + 1, STEP_W - 3, CELL_H - 2, top, bot);
    if (on) gfx_hline(s, x + 1, y + 1, STEP_W - 3, HEXC(0xF4F7F9));
    if (head) gfx_blend(s, x + 1, y + 1, STEP_W - 3, CELL_H - 2, HEXC(0xFFFFFF), on ? 3 : 4);
}

static void draw_note_preview(App *a, Surf *s, int c, int y)
{
    Project *p = &a->proj;
    gfx_round(s, STEP_X, y, 16 * STEP_W - 1, CELL_H, C_BORDER);
    gfx_fill(s, STEP_X + 1, y + 1, 16 * STEP_W - 3, CELL_H - 2, HEXC(0x2B373D));
    int lo = 127, hi = 0;
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != p->curPat || n->ch != c) continue;
        if (n->key < lo) lo = n->key;
        if (n->key > hi) hi = n->key;
    }
    if (hi < lo) return;
    int t0 = a->rackPage * DSFL_TICKS_PER_BAR, span = DSFL_TICKS_PER_BAR;
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != p->curPat || n->ch != c) continue;
        int st = n->start - t0, en = st + n->len;
        if (en <= 0 || st >= span) continue;
        if (st < 0) st = 0;
        if (en > span) en = span;
        int x0 = STEP_X + 2 + st * (16 * STEP_W - 5) / span, x1 = STEP_X + 2 + en * (16 * STEP_W - 5) / span;
        int yy = y + CELL_H - 4 - (hi > lo ? (n->key - lo) * (CELL_H - 7) / (hi - lo) : (CELL_H - 7) / 2);
        gfx_fill(s, x0, yy, x1 - x0 > 1 ? x1 - x0 - 1 : 1, 2, (n->flags & NOTE_SLIDE) ? HEXC(0xC9E7B4) : C_NOTE);
    }
}

static void draw_cell(App *a, Surf *s, int r, int st, int headCol)
{
    Project *p = &a->proj;
    Pattern *pt = cur_pat(a);
    int c = a->rackScroll + r, y = ROW_Y0 + r * ROW_H, x = STEP_X + st * STEP_W;
    if (c >= p->numChannels || p->notesIn[p->curPat][c] || a->graphMode) return;
    int idx = a->rackPage * 16 + st, dis = idx >= pt->lenSteps;
    const Step *sp = &pt->steps[c][dis ? 0 : idx];
    gfx_fill(s, x, y, STEP_W, ROW_H, row_bg(r));
    draw_step(s, x, y + 2, !dis && sp->on, sp->vel, (st / 4) & 1, st == headCol, dis);
    if (!dis && sp->on > 1)
        for (int k = 1; k < sp->on; k++) gfx_vline(s, x + 1 + ((STEP_W - 3) * k) / sp->on, y + 4, CELL_H - 4, HEXC(0x6B757C));
}

static void draw_button(App *a, Surf *s, int r)
{
    Project *p = &a->proj;
    int c = a->rackScroll + r, y = ROW_Y0 + r * ROW_H;
    if (c >= p->numChannels) return;
    Channel *ch = &p->ch[c];
    int sel = c == a->sel, aud = engine_channel_audible(p, c);
    Col bt = sel ? C_BTN_SEL_TOP : C_BTN_TOP, bb = sel ? C_BTN_SEL_BOT : C_BTN_BOT;
    if (a->flash[c]) {
        bt = gfx_mix(bt, HEXC(0xFFFFFF), 4);
        bb = gfx_mix(bb, HEXC(0xFFFFFF), 3);
    }
    gfx_fill(s, BTN_X, y, BTN_W, ROW_H, row_bg(r));
    y += OY;
    gfx_round(s, BTN_X, y + 2, BTN_W, 15, C_BORDER);
    gfx_grad(s, BTN_X + 1, y + 3, BTN_W - 2, 13, bt, bb);
    gfx_hline(s, BTN_X + 1, y + 3, BTN_W - 2, gfx_mix(bt, HEXC(0xFFFFFF), 4));
    if (ch->type != CH_SAMPLER) {
        static const uint32_t k_tc[CH_TYPES] = { 0, 0x5AB4E6, 0x7CC86A, 0, 0xE6B36A, 0xE67AB4, 0x4AA8F0 };
        gfx_fill(s, BTN_X + 1, y + 4, 2, 11, HEXC(k_tc[ch->type < CH_TYPES ? ch->type : 1]));
    }
    gfx_text_fit(s, F_SMALL, BTN_X + 4, y + 3, BTN_W - 7, ch->name, aud ? (sel ? HEXC(0xFFFFFF) : C_TEXT) : C_TEXT_DIM);
}

void rack_open_add(App *a)
{
    layout(a);
    int r = a->proj.numChannels - a->rackScroll;
    int y = ROW_Y0 + (r < 0 ? 0 : r >= ROWS ? ROWS - 1 : r) * ROW_H + ROW_H - 2;
    ui_dd_open(a, DD_ADD, BTN_X, y, 196);
}

void rack_add_pick(App *a, int i)
{
    int nb = audio_bank_count(), nm = nb ? nb : 1;
    if (i == 0) {
        int ch = act_add_channel(a, CH_SAMPLER, KIT_NONE);
        if (ch >= 0) {
            a->brTarget = 0;
            act_set_view(a, VIEW_BROWSER);
            app_status(a, "New channel: pick a sample");
        }
    } else if (i == nm + 1) {
        if (act_add_channel(a, CH_SYNTH, 0) >= 0) {
            a->plugOpen = 1;
            app_status(a, "DS Synth added");
        }
    } else if (i == nm + 2) {
        if (act_add_channel(a, CH_DRAW, 0) >= 0) {
            a->plugOpen = 1;
            app_status(a, "Wave Draw: draw a wave with the stylus");
        }
    } else if (i == nm + 3) {
        if (act_add_channel(a, CH_SYRUM, 0) >= 0) a->syrReq = 1;
    } else if (i == nm + 4) {
        rec_open(a);
        return;
    } else if (!nb) {
        if (act_add_channel(a, CH_ROMPLER, 0) >= 0) {
            a->plugOpen = 1;
            app_status(a, "DS Rompler added (run SETUP.bat for the full banks)");
        }
    } else if (act_add_channel(a, CH_ROMPLER, ADD_BANK + i - 1) >= 0) {
        a->plugOpen = 1;
        char m[48];
        snprintf(m, sizeof(m), "%s added: pick a sound", audio_bank_name(i - 1));
        app_status(a, m);
    }
    ui_mark_all(a);
}

static void draw_head_strip(App *a, Surf *s, int headCol)
{
    gfx_fill(s, 0, TITLE_H, GW, 3, C_WIN_DARK);
    if (headCol >= 0) gfx_fill(s, STEP_X + headCol * STEP_W, TITLE_H, STEP_W - 1, 2, C_ACCENT);
    a->rackHeadDrawn = headCol;
}

void rack_draw(App *a, Surf *s)
{
    s_app = a;
    layout(a);
    Project *p = &a->proj;
    Pattern *pt = cur_pat(a);
    char b[24];
    ui_titlebar(s, "", NULL);
    gfx_round(s, 14, 1, 82, 13, C_BORDER);
    gfx_grad(s, 15, 2, 80, 11, HEXC(0x56616A), HEXC(0x434C53));
    gfx_fill(s, 17, 4, 3, 7, PAT_COL(pt->color));
    gfx_text_fit(s, F_SMALL, 23, 1, 60, pt->name, C_TEXT);
    gfx_tri(s, 87, 6, 5, 3, 2, C_TEXT_DIM);

    ui_button(s, 98, 1, 13, 13, NULL, 0);
    gfx_hline(s, 101, 8, 6, C_TEXT);
    sprintf(b, "%d steps", pt->lenSteps);
    gfx_text_c(s, F_SMALL, 111, 36, 2, b, C_TEXT);
    ui_button(s, 147, 1, 13, 13, NULL, 0);
    gfx_hline(s, 150, 8, 6, C_TEXT);
    gfx_vline(s, 153, 5, 6, C_TEXT);
    {
        int on = a->drag == D_SWING;
        ui_button(s, 163, 1, 30, 13, NULL, on);
        sprintf(b, "%d%%", p->swing);
        gfx_text_c(s, F_SMALL, 163, 30, 2, b, on ? HEXC(0xFFC27A) : p->swing ? C_ACCENT : C_TEXT_DIM);
    }
    {
        Col lc = a->followLock ? HEXC(0xFFB04A) : C_TEXT_DIM;
        ui_button(s, 196, 1, 14, 13, NULL, a->followLock);
        int sy = a->followLock ? 3 : 2;
        gfx_hline(s, 201, sy, 4, lc);
        gfx_vline(s, 200, sy + 1, 7 - sy, lc);
        gfx_vline(s, 205, sy + 1, a->followLock ? 7 - sy : 2, lc);
        gfx_fill(s, 199, 7, 8, 5, lc);
    }
    if (pages(a) > 1) {
        ui_button(s, 212, 1, 12, 13, NULL, 0);
        gfx_tri(s, 216, 5, 4, 6, 1, C_TEXT);
        sprintf(b, "%d/%d", a->rackPage + 1, pages(a));
        gfx_text_c(s, F_SMALL, 224, 17, 2, b, C_ACCENT);
        ui_button(s, 241, 1, 12, 13, NULL, 0);
        gfx_tri(s, 245, 5, 4, 6, 0, C_TEXT);
    }

    int headCol = head_col(a);
    draw_head_strip(a, s, headCol);

    for (int r = 0; r < ROWS; r++) {
        int c = a->rackScroll + r;
        int y = ROW_Y0 + r * ROW_H;
        gfx_fill(s, 0, y, GW, ROW_H, row_bg(r));
        if (c >= p->numChannels) {
            if (c == p->numChannels && c < DSFL_CHANNELS) {
                gfx_round_rect(s, BTN_X, y + 2 + OY, BTN_W, 15, HEXC(0x56626A));
                gfx_text_c(s, F_SMALL, BTN_X, BTN_W, y + 3 + OY, "+ Add", C_TEXT_DIM);
            }
            continue;
        }
        Channel *ch = &p->ch[c];
        int sel = c == a->sel;

        gfx_led(s, LED_CX, y + ROW_H / 2, 1, ch->mute ? C_LED_OFF : (ch->solo ? C_ACCENT : C_GREEN));
        gfx_knob(s, VOL_CX, y + ROW_H / 2, 5, ch->vol, 0, 127, 0, 0);

        int fxFocus = a->fxEdit && sel, fy = y + OY;
        gfx_round(s, FX_X, fy + 2, FX_W, 15, fxFocus ? C_ACCENT : C_BORDER);
        gfx_fill(s, FX_X + 1, fy + 3, FX_W - 2, 13, fxFocus ? HEXC(0x3A2A18) : HEXC(0x262D31));
        if (ch->mixTrack) {
            sprintf(b, "%d", ch->mixTrack);
            gfx_text_c(s, F_SMALL, FX_X, FX_W, fy + 3, b, fxFocus ? C_ACCENT : C_TEXT);
        } else gfx_text_c(s, F_SMALL, FX_X, FX_W, fy + 3, "-", fxFocus ? C_ACCENT : C_TEXT_DIM);

        draw_button(a, s, r);
        if (p->notesIn[p->curPat][c]) draw_note_preview(a, s, c, y + 2);
        else
            for (int st = 0; st < 16; st++) draw_cell(a, s, r, st, headCol);
        gfx_round(s, SEL_X, y + 3, 4, CELL_H - 2, sel ? C_GREEN : HEXC(0x262D31));
        if (sel) {
            gfx_fill(s, 0, y, 2, ROW_H, C_ACCENT);
            gfx_hline(s, 0, y, GW, HEXC(0x5E6C75));
            gfx_hline(s, 0, y + ROW_H - 1, GW, HEXC(0x262D31));
        }
    }

    if (a->graphMode) {
        int gy = ROW_Y0, gh = AREA_H - 2;
        ui_panel(s, STEP_X - 1, gy, 16 * STEP_W + 1, gh);
        sprintf(b, "Velocity - %s", p->ch[a->sel].name);
        gfx_text(s, F_SMALL, STEP_X + 3, gy + 1, b, C_TEXT_DIM);
        if (p->notesIn[p->curPat][a->sel]) {
            gfx_text_c(s, F_SMALL, STEP_X, 16 * STEP_W, gy + gh / 2 - 6, "This channel uses the piano roll", C_TEXT_DIM);
        } else
            for (int st = 0; st < 16; st++) {
                int idx = a->rackPage * 16 + st;
                if (idx >= pt->lenSteps) continue;
                const Step *sp = &pt->steps[a->sel][idx];
                int h = sp->vel * (gh - 16) / 127, x = STEP_X + st * STEP_W;
                Col c = sp->on ? C_ACCENT : HEXC(0x4E5A61);
                gfx_fill(s, x + 1, gy + gh - 2 - h, STEP_W - 2, h, gfx_mix(c, HEXC(0x000000), 3));
                gfx_hline(s, x + 1, gy + gh - 2 - h, STEP_W - 2, c);
            }
    }
    if (p->numChannels + 1 > ROWS) ui_scrollbar(s, GW - 2, ROW_Y0, 2, ROWS * ROW_H, a->rackScroll, ROWS, p->numChannels + 1);
    else if (p->numChannels < DSFL_CHANNELS && ROW_Y0 + ROWS * ROW_H + 24 < DOCK_Y && !a->graphMode)
        gfx_text_c(s, F_SMALL, 0, GW, (ROW_Y0 + ROWS * ROW_H + DOCK_Y) / 2 - 5, "tap here to add a channel", HEXC(0x56626A));
    if (a->stepEd) draw_step_editor(a, s);
    memset(a->rackCells, 0, sizeof(a->rackCells));
    a->rackBtns = 0;
    a->rackVols = 0;
    a->rackHead = 0;
}

int rack_partial(App *a, Surf *s)
{
    s_app = a;
    layout(a);
    int any = 0;
    if (a->graphMode || a->picker || a->stepEd) return 0;
    if (a->rackHead) {
        int hc = head_col(a), old = a->rackHeadDrawn;
        if (hc != old) {
            draw_head_strip(a, s, hc);
            ui_rows(s, TITLE_H, ROW_Y0 + ROWS * ROW_H);
            for (int r = 0; r < ROWS; r++) {
                if (old >= 0) draw_cell(a, s, r, old, hc);
                if (hc >= 0) draw_cell(a, s, r, hc, hc);
            }
            any = 1;
        }
        a->rackHead = 0;
    }
    for (int r = 0; r < ROWS; r++) {
        if (a->rackCells[r] || (a->rackBtns & (1u << r)) || (a->rackVols & (1u << r)))
            ui_rows(s, ROW_Y0 + r * ROW_H, ROW_Y0 + (r + 1) * ROW_H);
        if (a->rackCells[r]) {
            for (int st = 0; st < 16; st++)
                if (a->rackCells[r] & (1u << st)) draw_cell(a, s, r, st, a->rackHeadDrawn);
            a->rackCells[r] = 0;
            any = 1;
        }
        if (a->rackBtns & (1u << r)) {
            draw_button(a, s, r);
            any = 1;
        }
        if (a->rackVols & (1u << r)) {
            int y = ROW_Y0 + r * ROW_H, c = a->rackScroll + r;
            gfx_fill(s, VOL_CX - 7, y, 15, ROW_H, row_bg(r));
            if (c < a->proj.numChannels) gfx_knob(s, VOL_CX, y + ROW_H / 2, 5, a->proj.ch[c].vol, 0, 127, 0, 0);
            any = 1;
        }
    }
    a->rackBtns = 0;
    a->rackVols = 0;
    return any;
}

void rack_flash(App *a, int ch)
{
    int r = ch - a->rackScroll;
    if (r >= 0 && r < ROWS) a->rackBtns |= (uint8_t)(1u << r);
}

static void env_shape(Surf *s, int x, int y, int w, int h, const uint8_t *prm, Col c)
{
    int at = prm[SP_ATK] * w / 4 / 127 + 1, dc = prm[SP_DEC] * w / 4 / 127 + 1, rl = prm[SP_REL] * w / 4 / 127 + 1;
    int sus = y + h - 1 - prm[SP_SUS] * (h - 2) / 127, x1 = x + at, x2 = x1 + dc, x3 = x + w - rl - 1;
    gfx_line(s, x, y + h - 1, x1, y + 1, c);
    gfx_line(s, x1, y + 1, x2, sus, c);
    gfx_line(s, x2, sus, x3, sus, c);
    gfx_line(s, x3, sus, x + w - 1, y + h - 1, c);
}

static int top_prm(App *a, int *prm, const char **lab)
{
    Ctl k[16];
    int n = plugin_ctls(a, k);
    for (int i = 0; i < n; i++) {
        prm[i] = k[i].p;
        lab[i] = k[i].label;
    }
    return n;
}

static void top_knobs(App *a, Surf *s, const char *kind)
{
    int prm[16];
    const char *lab[16];
    int n = top_prm(a, prm, lab);
    int cols = n <= 5 ? n : n == 14 || n == 7 ? 7 : 5;
    ui_top_knobs(a, s, prm, lab, n, cols);
    (void)kind;
}

static void mix_route(App *a, char *out, int n)
{
    const Channel *ch = &a->proj.ch[a->sel];
    if (ch->mixTrack) snprintf(out, n, "Insert %d: %s", ch->mixTrack, a->proj.mix[ch->mixTrack].name);
    else snprintf(out, n, "Master");
}

static void synth_top(App *a, Surf *s, Channel *ch)
{
    char t[48], r[40];
    const SynthPreset *sp = instr_synth(ch->preset);
    ui_topwin(s, ch->name, "DS Synth");
    int w = (COL_W - GAP) / 2;
    ui_panel(s, COL_X, TOP_Y0, w, TOP_DISP_H);
    {
        int x = COL_X + 3, y = TOP_Y0 + 4, ww = w - 6, h = TOP_DISP_H - 8, mid = y + h / 2, py = mid;
        gfx_hline(s, x, mid, ww, HEXC(0x34404A));
        for (int i = 0; i < ww; i++) {
            int ph = i * 512 / ww & 255, v = 0;
            for (int o = 0; o < 2; o++) {
                int wv = ch->prm[o ? SP_OSC2 : SP_OSC1], val;
                switch (wv) {
                case 0: val = 128 - ph; break;
                case 1: val = ph < 128 ? 100 : -100; break;
                case 2: val = ph < 128 ? -128 + ph * 2 : 383 - ph * 2; break;
                case 3: {
                    static const int8_t sq[16] = { 0, 49, 90, 117, 127, 117, 90, 49, 0, -49, -90, -117, -127, -117, -90, -49 };
                    val = sq[ph >> 4];
                    break;
                }
                default: val = ((int32_t)((uint32_t)i * 1103515245u + 12345u) >> 16) % 200 - 100; break;
                }
                v += o ? val * ch->prm[SP_MIX] / 127 : val;
            }
            int yy = mid - v * (h / 2 - 1) / 230;
            if (i) gfx_line(s, x + i - 1, py, x + i, yy, HEXC(0x9CC7DA));
            py = yy;
        }
    }
    ui_panel(s, COL_X + w + GAP, TOP_Y0, w, TOP_DISP_H);
    env_shape(s, COL_X + w + GAP + 4, TOP_Y0 + 5, w - 8, TOP_DISP_H - 10, ch->prm, HEXC(0x9CC7DA));
    snprintf(t, sizeof(t), "%s", sp->name);
    snprintf(r, sizeof(r), "%s+%s   %d / %d", instr_wave_name(ch->prm[SP_OSC1]), instr_wave_name(ch->prm[SP_OSC2]),
            instr_synth_pos(ch->preset) + 1, instr_synth_menu_count());
    ui_info(s, TOP_INFO_Y, t, a->param == P_PRESET ? HEXC(0xFFC27A) : C_ACCENT, r);
    top_knobs(a, s, "DS Synth");
}

static void rompler_top(App *a, Surf *s, Channel *ch)
{
    char t[32];
    ui_topwin(s, ch->name, chan_type_name(ch));
    ParamInfo pi;
    param_info(a, P_PRESET, &pi);
    ui_panel(s, COL_X, TOP_Y0, COL_W, TOP_DISP_H);
    ui_wave(s, COL_X + 2, TOP_Y0 + 2, COL_W - 4, TOP_DISP_H - 4, audio_wave(a->sel), HEXC(0x9CE0A0));
    snprintf(t, sizeof(t), "%d / %d", pi.val + 1, pi.max + 1);
    ui_info(s, TOP_INFO_Y, pi.text, a->param == P_PRESET ? HEXC(0xFFC27A) : C_ACCENT, t);
    top_knobs(a, s, NULL);
}

static void draw_top(App *a, Surf *s, Channel *ch)
{
    char r[40];
    ui_topwin(s, ch->name, "Wave Draw");
    int x0 = COL_X, y0 = TOP_Y0, w = COL_W, h = TOP_DISP_H, mid = y0 + h / 2;
    ui_panel(s, x0, y0, w, h);
    gfx_hline(s, x0 + 2, mid, w - 4, HEXC(0x34404A));
    const int8_t *wv = instr_draw_wave(ch);
    int py = mid;
    for (int i = 0; i < w - 4; i++) {
        int k = (i * 2 * DRAW_N / (w - 4)) % DRAW_N, y = mid - wv[k] * (h / 2 - 4) / 127;
        if (i) gfx_line(s, x0 + 1 + i, py, x0 + 2 + i, y, HEXC(0xF29AC8));
        py = y;
    }
    mix_route(a, r, sizeof(r));
    ui_info(s, TOP_INFO_Y, "Drawn wave", C_TEXT, r);
    top_knobs(a, s, NULL);
}

static void syrum_top(App *a, Surf *s, Channel *ch)
{
    char r[40];
    ui_topwin(s, ch->name, "Syrum");
    int x0 = COL_X, y0 = TOP_Y0, w = COL_W, h = TOP_DISP_H, mid = y0 + h / 2;
    ui_panel(s, x0, y0, w, h);
    gfx_hline(s, x0 + 2, mid, w - 4, HEXC(0x34404A));
    int16_t v[GW];
    if (syrum_host_wave(v, w - 4)) {
        int py = mid;
        for (int i = 0; i < w - 4; i++) {
            int y = mid - v[i] * (h / 2 - 4) / 32768;
            if (i) gfx_line(s, x0 + 1 + i, py, x0 + 2 + i, y, HEXC(0x8FE56A));
            py = y;
        }
    }
    mix_route(a, r, sizeof(r));
    ui_info(s, TOP_INFO_Y, a->proj.syrum[0] ? (const char *)a->proj.syrum : "Syrum", C_ACCENT, r);
    top_knobs(a, s, NULL);
}

void rack_top(App *a, Surf *s)
{
    Channel *ch = &a->proj.ch[a->sel];
    char r[40];
    if (ch->type == CH_SYNTH) {
        synth_top(a, s, ch);
        return;
    }
    if (ch->type == CH_ROMPLER) {
        rompler_top(a, s, ch);
        return;
    }
    if (ch->type == CH_DRAW) {
        draw_top(a, s, ch);
        return;
    }
    if (ch->type == CH_SYRUM) {
        syrum_top(a, s, ch);
        return;
    }
    ui_topwin(s, ch->name, ch->type == CH_SLICER ? "Slicer" : "Sampler");
    ui_panel(s, COL_X, TOP_Y0, COL_W, TOP_DISP_H);
    ui_wave(s, COL_X + 2, TOP_Y0 + 2, COL_W - 4, TOP_DISP_H - 4, audio_wave(a->sel), HEXC(0x9CC7DA));
    mix_route(a, r, sizeof(r));
    ui_info(s, TOP_INFO_Y, audio_label(a->sel), C_TEXT, r);
    top_knobs(a, s, NULL);
}

static int row_of(App *a, int y)
{
    int r = (y - ROW_Y0) / ROW_H;
    return (y < ROW_Y0 || r >= ROWS) ? -1 : a->rackScroll + r;
}

static void set_step(App *a, int c, int idx, int v)
{
    Step *sp = &cur_pat(a)->steps[c][idx];
    if (sp->on == v) return;
    sp->on = (uint8_t)v;
    int r = c - a->rackScroll, st = idx - a->rackPage * 16;
    if (r >= 0 && r < ROWS && st >= 0 && st < 16) a->rackCells[r] |= (uint16_t)(1u << st);
}

static void set_len(App *a, int len)
{
    Pattern *pt = cur_pat(a);
    if (len < 16) len = 16;
    if (len > DSFL_MAX_STEPS) len = DSFL_MAX_STEPS;
    pt->lenSteps = (uint8_t)len;
    if (a->rackPage >= pages(a)) a->rackPage = pages(a) - 1;
    ui_mark_all(a);
}

#define SE_X 36
#define SE_Y 26
#define SE_W 184
#define SE_H 142

static void draw_step_editor(App *a, Surf *s)
{
    Project *p = &a->proj;
    const Step *sp = &cur_pat(a)->steps[a->stepCh][a->stepIdx];
    char t[40];
    gfx_blend(s, 0, TITLE_H, GW, DOCK_Y - TITLE_H, HEXC(0x000000), 6);
    snprintf(t, sizeof(t), "Step %d - %s", a->stepIdx + 1, p->ch[a->stepCh].name);
    ui_window(s, SE_X, SE_Y, SE_W, SE_H, t);
    ui_close_win(s, SE_X, SE_Y, SE_W);
    gfx_text(s, F_SMALL, SE_X + 8, SE_Y + 18, "ROLL", C_TEXT_DIM);
    for (int i = 0; i < 4; i++) {
        snprintf(t, sizeof(t), "%dx", i + 1);
        ui_button(s, SE_X + 44 + i * 33, SE_Y + 17, 31, 16, t, sp->on == i + 1);
    }
    gfx_text(s, F_SMALL, SE_X + 8, SE_Y + 42, "VEL", C_TEXT_DIM);
    gfx_round(s, SE_X + 44, SE_Y + 42, 130, 14, C_BORDER);
    gfx_fill(s, SE_X + 45, SE_Y + 43, 128, 12, HEXC(0x1E2427));
    gfx_fill(s, SE_X + 45, SE_Y + 43, sp->vel * 128 / 127, 12, C_ACCENT);
    snprintf(t, sizeof(t), "%d", sp->vel);
    gfx_text_c(s, F_SMALL, SE_X + 44, 130, SE_Y + 42, t, HEXC(0xFFFFFF));
    gfx_text(s, F_SMALL, SE_X + 8, SE_Y + 66, "PITCH", C_TEXT_DIM);
    ui_button(s, SE_X + 44, SE_Y + 64, 24, 16, "-", 0);
    snprintf(t, sizeof(t), "%+d st", sp->pitch);
    gfx_text_c(s, F_BODY, SE_X + 70, 58, SE_Y + 64, t, C_TEXT);
    ui_button(s, SE_X + 130, SE_Y + 64, 24, 16, "+", 0);
    gfx_text_fit(s, F_SMALL, SE_X + 8, SE_Y + 88, SE_W - 16, "Tap outside this window to close it.", C_TEXT_DIM);
    ui_button(s, SE_X + 8, SE_Y + 114, 80, 16, "Delete", 0);
    ui_button(s, SE_X + SE_W - 88, SE_Y + 114, 80, 16, "Done", 1);
}

static void step_editor_touch(App *a, Input *in)
{
    Step *sp = &cur_pat(a)->steps[a->stepCh][a->stepIdx];
    int x = in->tx - SE_X, y = in->ty - SE_Y;
    if (in->tdown && !ui_at(in->tx, in->ty, SE_X, SE_Y, SE_W, SE_H)) {
        a->stepEd = 0;
        ui_mark_all(a);
        return;
    }
    if (in->tdown && y < 15 && x >= SE_W - 20) {
        a->stepEd = 0;
        ui_mark_all(a);
        return;
    }
    if (in->tdown) {
        if (y >= 17 && y < 33 && x >= 44 && x < 44 + 4 * 33) {
            sp->on = (uint8_t)((x - 44) / 33 + 1);
            if (!a->tr.playing) act_audition(a, a->stepCh, sp->pitch);
        } else if (y >= 64 && y < 80 && x >= 44 && x < 68) {
            if (sp->pitch > -12) sp->pitch--;
            if (!a->tr.playing) act_audition(a, a->stepCh, sp->pitch);
        } else if (y >= 64 && y < 80 && x >= 130 && x < 154) {
            if (sp->pitch < 12) sp->pitch++;
            if (!a->tr.playing) act_audition(a, a->stepCh, sp->pitch);
        } else if (y >= 112 && y < 132 && x < 90) {
            sp->on = 0;
            a->stepEd = 0;
        } else if (y >= 112 && y < 132 && x >= SE_W - 90) a->stepEd = 0;
        ui_mark_all(a);
    }
    if (in->touching && in->startY - SE_Y >= 40 && in->startY - SE_Y < 58) {
        int v = (x - 45) * 127 / 128;
        v = v < 1 ? 1 : v > 127 ? 127 : v;
        if (v != sp->vel) {
            sp->vel = (uint8_t)v;
            a->dirtyBot = 1;
        }
    }
}

void rack_touch(App *a, Input *in)
{
    Project *p = &a->proj;
    layout(a);
    Pattern *pt = cur_pat(a);
    if (a->stepEd) {
        step_editor_touch(a, in);
        return;
    }
    if (in->tup) {
        if (a->drag == D_BTN && a->dragC) act_set_view(a, VIEW_PIANO);
        a->drag = D_NONE;
        return;
    }

    if (in->tdown) {
        a->drag = D_NONE;
        int x = in->tx, y = in->ty;
        int wasFx = a->fxEdit;
        a->fxEdit = 0;
        if (wasFx) ui_mark_all(a);
        if (y < TITLE_H) {
            if (x >= 12 && x < 97) ui_dd_open(a, DD_PATTERN, 12, TITLE_H - 1, 140);
            else if (x >= 97 && x < 112) set_len(a, pt->lenSteps - 16);
            else if (x >= 146 && x < 161) set_len(a, pt->lenSteps + 16);
            else if (x >= 161 && x < 195) {
                a->drag = D_SWING;
                a->plMoved = 0;
                a->dragB = p->swing;
                a->param = P_SWING;
                app_status(a, "Swing: drag right / left (every 2nd 16th)");
                ui_mark_all(a);
            } else if (x >= 195 && x < 211) {
                a->followLock ^= 1;
                app_status(a, a->followLock ? "View locked: it stays on this page" : "View follows the playhead");
                ui_mark_all(a);
            } else if (pages(a) > 1 && x >= 211) {
                a->rackPage = (a->rackPage + (x < 232 ? pages(a) - 1 : 1)) % pages(a);
                ui_mark_all(a);
            }
            return;
        }
        int c = row_of(a, y);
        if (c < 0 || (c == p->numChannels && c < DSFL_CHANNELS)) {
            if (p->numChannels < DSFL_CHANNELS && (c >= 0 ? ui_at(x, y, BTN_X, 0, BTN_W, GH) : y >= ROW_Y0 + ROWS * ROW_H))
                rack_open_add(a);
            return;
        }
        if (c >= p->numChannels) return;
        Channel *ch = &p->ch[c];

        if (a->graphMode && x >= STEP_X && x < STEP_X + 16 * STEP_W) {
            a->drag = D_GRAPH;
        } else if (x < 15) {
            if (in->held & KEY_L) ch->solo ^= 1;
            else ch->mute ^= 1;
            ui_mark_all(a);
        } else if (x < FX_X - 1) {
            a->drag = D_VOL;
            a->dragA = c;
            a->dragB = ch->vol;
            act_select_channel(a, c);
        } else if (x < BTN_X - 1) {
            int same = wasFx && c == a->sel;
            act_select_channel(a, c);
            a->fxEdit = !same;
            if (a->fxEdit) app_status(a, "D-pad: mixer track   tap elsewhere = done");
            ui_mark_all(a);
        } else if (x < BTN_X + BTN_W) {
            a->drag = D_BTN;
            a->dragA = c;
            a->dragB = a->rackScroll;
            a->dragC = c == a->sel;
            act_select_channel(a, c);
            act_audition(a, c, 0);
        } else if (x < STEP_X + 16 * STEP_W) {
            int st = (x - STEP_X) / STEP_W, idx = a->rackPage * 16 + st;
            if (c != a->sel) act_select_channel(a, c);
            if (p->notesIn[p->curPat][c]) {
                act_set_view(a, VIEW_PIANO);
                return;
            }
            if (idx >= pt->lenSteps) return;
            int v = pt->steps[c][idx].on;
            if (in->held & KEY_R) {
                set_step(a, c, idx, v == 0 ? 2 : (v >= DSFL_MAX_ROLL ? 1 : v + 1));
                if (!a->tr.playing) act_audition(a, c, 0);
            } else {
                a->drag = D_PAINT;
                a->stepCh = c;
                a->stepIdx = idx;
                a->dragC = v;
                a->dragA = v ? 0 : a->brush;
                set_step(a, c, idx, a->dragA);
                if (a->dragA && !a->tr.playing) act_audition(a, c, pt->steps[c][idx].pitch);
            }
        } else {
            act_select_channel(a, c);
        }
    }

    int dy = in->ty - in->startY;
    switch (a->drag) {
    case D_PAINT: {
        int ddx = in->tx - in->startX;
        if (in->frames >= 24 && ddx > -4 && ddx < 4 && dy > -4 && dy < 4) {
            Step *sp = &pt->steps[a->stepCh][a->stepIdx];
            sp->on = (uint8_t)(a->dragC ? a->dragC : (a->brush ? a->brush : 1));
            a->stepEd = 1;
            a->drag = D_NONE;
            ui_mark_all(a);
            break;
        }
        static int s_painted;
        if (in->tdown) s_painted = 0;
        int adx = ddx < 0 ? -ddx : ddx, ady = dy < 0 ? -dy : dy;
        if (!s_painted && ady >= 10 && ady > adx * 2) {
            set_step(a, a->stepCh, a->stepIdx, a->dragC);
            a->drag = D_SCROLL;
            a->dragB = a->rackScroll;
            ui_mark_all(a);
            break;
        }
        int c = a->stepCh;
        if (in->tx < STEP_X || in->tx >= STEP_X + 16 * STEP_W) break;
        int idx = a->rackPage * 16 + (in->tx - STEP_X) / STEP_W;
        if (idx < pt->lenSteps && idx != a->stepIdx) s_painted = 1;
        if (idx < pt->lenSteps && pt->steps[c][idx].on != a->dragA) set_step(a, c, idx, a->dragA);
        break;
    }
    case D_VOL: {
        int v = a->dragB - dy * 2;
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if (v != p->ch[a->dragA].vol) {
            p->ch[a->dragA].vol = (uint8_t)v;
            int rr = a->dragA - a->rackScroll;
            if (rr >= 0 && rr < ROWS) a->rackVols |= (uint8_t)(1u << rr);
        }
        autorec_value(a, P_CH_VOL);
        break;
    }
    case D_SWING: {
        int ddx = in->tx - in->startX;
        if (!a->plMoved && ddx > -5 && ddx < 5 && dy > -5 && dy < 5) break;
        a->plMoved = 1;
        int v = a->dragB + ddx - dy / 2;
        v = v < 0 ? 0 : v > DSFL_SWING_MAX ? DSFL_SWING_MAX : v;
        if (v != p->swing) {
            param_set(a, P_SWING, v);
            char m[32];
            snprintf(m, sizeof(m), "Swing %d%%", v);
            app_status(a, m);
            a->dirtyBot = 1;
        } else autorec_value(a, P_SWING);
        break;
    }
    case D_BTN: {
        int ddx = in->tx - in->startX;
        if (in->frames >= 24 && ddx > -4 && ddx < 4 && dy > -4 && dy < 4) {
            a->ddCh = a->dragA;
            a->drag = D_NONE;
            int r = a->dragA - a->rackScroll, yy = ROW_Y0 + r * ROW_H + ROW_H;
            ui_dd_open(a, DD_CHANNEL, BTN_X, yy, 150);
            break;
        }
        if (dy > 8 || dy < -8) a->drag = D_SCROLL;
        else break;
    }
    case D_SCROLL: {
        int maxS = p->numChannels + 1 - ROWS;
        if (maxS < 0) maxS = 0;
        int sc = a->dragB - dy / ROW_H;
        sc = sc < 0 ? 0 : sc > maxS ? maxS : sc;
        if (sc != a->rackScroll) {
            a->rackScroll = sc;
            a->dirtyBot = 1;
        }
        break;
    }
    case D_GRAPH: {
        if (in->tx < STEP_X || in->tx >= STEP_X + 16 * STEP_W) break;
        int idx = a->rackPage * 16 + (in->tx - STEP_X) / STEP_W;
        if (idx >= pt->lenSteps) break;
        int gh = AREA_H - 2;
        int v = (ROW_Y0 + gh - 2 - in->ty) * 127 / (gh - 16);
        pt->steps[a->sel][idx].vel = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
        a->dirtyBot = 1;
        break;
    }
    default: break;
    }
}

int rack_owns_dpad(App *a) { return a->fxEdit; }

int rack_row_h(const App *a)
{
    layout(a);
    return ROW_H;
}

void rack_keys(App *a, Input *in)
{
    Project *p = &a->proj;
    layout(a);
    static int s_lFrames, s_lCombo;
    int lOnly = (in->held & KEY_L) && !(in->held & KEY_R);
    if (!(in->held & KEY_L)) {
        s_lFrames = 0;
        s_lCombo = 0;
    } else {
        if (s_lFrames < 255) s_lFrames++;
        if (in->held & (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_START | KEY_SELECT | KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)) s_lCombo = 1;
    }
    int g = lOnly && !s_lCombo && (s_lFrames >= 24 || in->touching || a->graphMode);
    if (g != a->graphMode) {
        a->graphMode = g;
        a->dirtyBot = 1;
    }

    if (a->picker) {
        if (in->down & KEY_B) {
            a->picker = 0;
            ui_mark_all(a);
        }
        return;
    }
    if (a->stepEd) {
        if (in->down & (KEY_A | KEY_B)) {
            a->stepEd = 0;
            ui_mark_all(a);
        }
        return;
    }
    if (a->plugOpen && (in->down & KEY_B)) {
        a->plugOpen = 0;
        a->tweak = 0;
        ui_mark_all(a);
        return;
    }
    if (a->fxEdit) {
        Channel *ch = &p->ch[a->sel];
        int d = ((in->rep & (KEY_UP | KEY_RIGHT)) ? 1 : 0) - ((in->rep & (KEY_DOWN | KEY_LEFT)) ? 1 : 0);
        if (d) {
            ch->mixTrack = (uint8_t)((ch->mixTrack + d + DSFL_MIX_INSERTS + 1) % (DSFL_MIX_INSERTS + 1));
            ui_mark_all(a);
        }
        if (in->down & (KEY_A | KEY_B)) {
            a->fxEdit = 0;
            ui_mark_all(a);
        }
        return;
    }
    if (in->rep & (KEY_UP | KEY_DOWN)) {
        act_select_channel(a, (a->sel + ((in->rep & KEY_UP) ? p->numChannels - 1 : 1)) % p->numChannels);
        if (a->sel < a->rackScroll) a->rackScroll = a->sel;
        if (a->sel >= a->rackScroll + ROWS) a->rackScroll = a->sel - ROWS + 1;
    }
    if (in->down & KEY_Y) {
        if (in->held & KEY_L) {
            app_lock();
            engine_clear_channel(p, p->curPat, a->sel);
            app_unlock();
            app_status(a, "Channel cleared in this pattern");
            ui_mark_all(a);
        } else act_audition(a, a->sel, 0);
    }
    if (a->tr.playing && !a->followLock && pages(a) > 1 && a->tr.step / 16 != a->rackPage) {
        a->rackPage = a->tr.step / 16;
        a->dirtyBot = 1;
    }
}
