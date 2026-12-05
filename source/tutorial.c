#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "ui.h"

enum { T_KICK, T_CLAP, T_HATS, T_ROLL, T_PLAY, T_808, T_NOTES, T_XY, T_SAVE, T_EXPORT, T_DONE, T_STEPS };
enum { CH_KICK = 0, CH_CLAP, CH_HAT, CH_808 };

typedef struct {
    const char *l1, *l2;
    int view;
} TStep;
static const TStep k_steps[T_STEPS] = {
    { "Let's make a beat! First the kick:", "tap the glowing steps on the Kick row.", VIEW_RACK },
    { "Now the clap, on the 2 and the 4:", "tap the glowing Clap steps.", VIEW_RACK },
    { "Hi-hats: drag your stylus across", "the whole Hat row to fill it.", VIEW_RACK },
    { "Make the hats roll! Hold R and", "tap a Hat step (try a few).", VIEW_RACK },
    { "Press START to hear your beat.", "(START again stops it.)", -1 },
    { "Bass time: tap the 808 channel twice", "to open its piano roll.", -1 },
    { "Draw 808 notes: tap the grid.", "Higher up = higher note. Draw 3 or more.", VIEW_PIANO },
    { "Open the Pads (dock), tab XY, and", "drag around: filter the whole beat!", -1 },
    { "Nice! Save it: press L + START.", "It goes in a slot in File.", -1 },
    { "Export it: press L + X. You get a", "WAV and a picture to share.", -1 },
    { "You made a beat! Keep adding sounds,", "or import a MIDI file in File > New...", -1 },
};

static const int k_kickSteps[2] = { 0, 10 }, k_clapSteps[2] = { 4, 12 };

void tut_start(App *a)
{
    act_new_tutorial(a);
    a->tweak = 0;
    a->plugOpen = 0;
    act_set_view(a, VIEW_RACK);
    a->tut = 1;
    a->tutStep = T_KICK;
    a->tutMenu = 0;
    a->tutFrame = a->frameNo;
    a->tutSaved = a->tutExported = 0;
    ui_mark_all(a);
}

static void tut_stop(App *a)
{
    a->tut = 0;
    a->tutMenu = 0;
    app_status(a, "Tutorial closed - the beat is yours");
    ui_mark_all(a);
}

static int step_on(const App *a, int ch, int k) { return a->proj.pat[a->proj.curPat].steps[ch][k].on != 0; }

static int done(App *a)
{
    const Project *p = &a->proj;
    int n = 0;
    switch (a->tutStep) {
    case T_KICK: return step_on(a, CH_KICK, k_kickSteps[0]) && step_on(a, CH_KICK, k_kickSteps[1]);
    case T_CLAP: return step_on(a, CH_CLAP, k_clapSteps[0]) && step_on(a, CH_CLAP, k_clapSteps[1]);
    case T_HATS:
        for (int k = 0; k < 16; k++) n += step_on(a, CH_HAT, k);
        return n >= 12;
    case T_ROLL:
        for (int k = 0; k < 16; k++) n += p->pat[p->curPat].steps[CH_HAT][k].on >= 2;
        return n >= 1;
    case T_PLAY: return a->tr.playing;
    case T_808: return a->view == VIEW_PIANO && a->sel == CH_808;
    case T_NOTES:
        for (int i = 0; i < p->noteCount; i++) n += p->notes[i].ch == CH_808;
        return n >= 3;
    case T_XY: return a->view == VIEW_PADS && a->padMode == 2 && a->xyActive;
    case T_SAVE: return a->tutSaved;
    case T_EXPORT: return a->tutExported && !a->shareOpen;
    default: return 0;
    }
}

void tut_tick(App *a)
{
    if (!a->tut) return;
    if (a->tutStep < T_DONE && done(a) && a->frameNo - a->tutFrame > 20) {
        a->tutStep++;
        a->tutFrame = a->frameNo;
        ui_mark_all(a);
    }
    if (a->tutStep == T_NOTES && a->prTool != 0) a->prTool = 0;
    if ((a->frameNo & 15) == 0 && !a->fileOpen && !a->shareOpen) a->dirtyBot = 1;
    if (a->tutStep == T_DONE && a->frameNo - a->tutFrame > 60 * 8) tut_stop(a);
}

typedef struct {
    int x, y, w, h;
} TRect;
static TRect dock_btn(int i)
{
    TRect r = { i * SX(36), DOCK_Y, SX(36), DOCK_H };
    return r;
}

static int targets(App *a, TRect *out)
{
    const TStep *st = &k_steps[a->tutStep];
    if (st->view >= 0 && (int)a->view != st->view) {
        out[0] = dock_btn(st->view == VIEW_RACK ? 1 : st->view == VIEW_PIANO ? 2 : 3);
        return 1;
    }
    // the rack's layout (view_rack.c): steps at SX(105) + k * SX(9), channel buttons at SX(47)
    int rowY = TITLE_H + 3, n = 0, rh = rack_row_h(a), sx = SX(105), sw = SX(9);
    switch (a->tutStep) {
    case T_KICK:
        for (int i = 0; i < 2; i++)
            if (!step_on(a, CH_KICK, k_kickSteps[i]))
                out[n++] = (TRect){ sx + k_kickSteps[i] * sw, rowY + (CH_KICK - a->rackScroll) * rh, sw, rh };
        return n;
    case T_CLAP:
        for (int i = 0; i < 2; i++)
            if (!step_on(a, CH_CLAP, k_clapSteps[i]))
                out[n++] = (TRect){ sx + k_clapSteps[i] * sw, rowY + (CH_CLAP - a->rackScroll) * rh, sw, rh };
        return n;
    case T_HATS: out[0] = (TRect){ sx, rowY + (CH_HAT - a->rackScroll) * rh, 16 * sw, rh }; return 1;
    case T_ROLL: out[0] = (TRect){ sx + 14 * sw, rowY + (CH_HAT - a->rackScroll) * rh, sw, rh }; return 1;
    case T_808:
        if (a->view == VIEW_RACK && a->sel != CH_808) {
            out[0] = (TRect){ SX(47), rowY + (CH_808 - a->rackScroll) * rh, SX(56), rh };
            return 1;
        }
        out[0] = dock_btn(2);
        return 1;
    case T_NOTES: out[0] = (TRect){ SX(25), TITLE_H + SY(11), SX(222), SY(142) }; return 1; // piano grid
    case T_XY:
        if (a->view != VIEW_PADS) {
            out[0] = dock_btn(3);
            return 1;
        }
        if (a->padMode != 2) {
            out[0] = (TRect){ SX(76), 0, SX(38), TITLE_H };
            return 1;
        }
        return 0;
    default: return 0;
    }
}

#define MW_X ((LW - 160) / 2) // tutorial menu window
#define MW_Y SY(46)
void tut_draw_bot(App *a, Surf *s)
{
    if (!a->tut) return;
    TRect r[4];
    int n = targets(a, r), on = (a->frameNo >> 4) & 1;
    Col c = on ? C_ACCENT : HEXC(0xFFD46A);
    for (int i = 0; i < n; i++) {
        gfx_rect(s, r[i].x - 1, r[i].y - 1, r[i].w + 2, r[i].h + 2, c);
        if (on) gfx_rect(s, r[i].x - 2, r[i].y - 2, r[i].w + 4, r[i].h + 4, C_ACCENT_DIM);
    }
    if (a->tutMenu) {
        gfx_blend(s, 0, 0, s->w, DOCK_Y, HEXC(0x000000), 7);
        ui_window(s, MW_X, MW_Y, 160, 86, "Tutorial");
        ui_close_win(s, MW_X, MW_Y, 160);
        ui_button(s, MW_X + 10, MW_Y + 22, 140, 16, "Skip this step", 0);
        ui_button(s, MW_X + 10, MW_Y + 42, 140, 16, "Quit tutorial", 0);
        ui_button(s, MW_X + 10, MW_Y + 62, 140, 16, "Keep going", 1);
    }
}

int tut_menu_touch(App *a, Input *in)
{
    if (!a->tut || !a->tutMenu) return 0;
    if (!in->tdown) return 1;
    if (in->ty >= DOCK_Y) return 0;
    int x = in->tx, y = in->ty;
    if (x >= MW_X + 10 && x < MW_X + 150) {
        if (y >= MW_Y + 22 && y < MW_Y + 38 && a->tutStep < T_DONE) {
            a->tutStep++;
            a->tutFrame = a->frameNo;
        } else if (y >= MW_Y + 42 && y < MW_Y + 58) {
            tut_stop(a);
            return 1;
        }
    }
    a->tutMenu = 0;
    ui_mark_all(a);
    return 1;
}

void tut_draw_top(App *a, Surf *s)
{
    if (!a->tut) return;
    const TStep *st = &k_steps[a->tutStep];
    int top = SY(112), y = top + (GH - top - 46) / 2;
    gfx_fill(s, 0, top, s->w, GH - top, C_DESK);
    gfx_hline(s, 0, top, s->w, C_BORDER);
    gfx_round(s, 4, y, s->w - 8, 46, C_ACCENT);
    gfx_round(s, 6, y + 2, s->w - 12, 42, HEXC(0x262D32));
    gfx_disc(s, 24, y + 23, 11, C_ACCENT);
    gfx_disc(s, 21, y + 19, 3, gfx_mix(C_ACCENT, HEXC(0xFFFFFF), 7));
    gfx_fill(s, 23, y + 8, 3, 5, HEXC(0x6B4A2A));
    gfx_fill(s, 26, y + 8, 6, 3, C_GREEN);
    gfx_text_fit(s, F_BODY, 42, y + 5, s->w - 50, st->l1, C_TEXT);
    gfx_text_fit(s, F_BODY, 42, y + 19, s->w - 50, st->l2, C_TEXT);
    char t[24];
    if (a->tutStep < T_DONE) snprintf(t, sizeof(t), "step %d / %d", a->tutStep + 1, T_DONE);
    else snprintf(t, sizeof(t), "done!");
    gfx_text(s, F_SMALL, 42, y + 33, t, C_ACCENT);
    gfx_text_r(s, F_SMALL, s->w - 10, y + 33, "? = skip", HEXC(0x6E7A82));
}
