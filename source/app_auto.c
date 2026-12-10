#include <stdio.h>
#include <string.h>

#include "audio_ds.h"
#include "automation.h"
#include "ui.h"
#include "views.h"

static uint32_t s_from[DSFL_AUTO_LANES];
static uint32_t s_touch[DSFL_AUTO_LANES];
static uint32_t s_start[DSFL_AUTO_LANES];
static uint8_t s_live;
static int s_fullWarned;
static uint32_t s_lastPos;

int autorec_index(const App *a, int param)
{
    switch (auto_per_channel(param)) {
    case 0: return 0;
    case 1: return a->sel;
    case 2:
        if (!a->mixSel && param != P_MIX_VOL) return -1;
        return a->mixSel;
    default: return -1;
    }
}

void autorec_lane_label(const Project *p, int lane, char *top, int tn, char *bot, int bn)
{
    const AutoLane *l = &p->lane[lane];
    int kind = auto_per_channel(l->param);
    if (kind == 1) snprintf(top, (size_t)tn, "%s", p->ch[l->idx].name);
    else if (kind == 2) snprintf(top, (size_t)tn, "%s", l->idx ? p->mix[l->idx].name : "Master");
    else snprintf(top, (size_t)tn, "%s", auto_syrum_id(l->param) >= 0 ? "Syrum" : "Song");
    snprintf(bot, (size_t)bn, "%s", auto_param_name(l->param));
}

static void tidy_lane(App *a, int lane)
{
    AutoLane *l = &a->proj.lane[lane];
    int lo = 0, hi = 127;
    auto_range(l->param, &lo, &hi);
    int tol = (hi - lo) / 50;
    uint32_t end = a->tr.pos > s_start[lane] ? a->tr.pos : 0xFFFF;
    app_lock();
    auto_simplify(l, s_start[lane], end, tol < 1 ? 1 : tol);
    app_unlock();
    a->dirtyBot = 1;
}

void autorec_forget(void)
{
    s_live = 0;
    g_autoHold = 0;
    for (int i = 0; i < DSFL_AUTO_LANES; i++) s_touch[i] = 0;
}

void autorec_toggle(App *a)
{
    if (a->autoRec)
        for (int i = 0; i < DSFL_AUTO_LANES; i++)
            if ((g_autoHold >> i) & 1) tidy_lane(a, i);
    a->autoRec = !a->autoRec;
    s_live = 0;
    s_fullWarned = 0;
    g_autoHold = 0;
    if (a->autoRec) {
        if (!a->proj.songMode) {
            int was = a->tr.playing;
            if (was) audio_stop();
            a->proj.songMode = 1;
        }
        if (!a->tr.playing) act_play_toggle(a);
        app_status(a, "REC (song mode): move a knob to record it");
    } else app_status(a, "Recording off");
    ui_mark_all(a);
}

static void touched(App *a, int lane)
{
    uint32_t pos = a->tr.pos;
    if (!((s_live >> lane) & 1) || a->frameNo - s_touch[lane] > 20) {
        s_from[lane] = pos ? pos - 1 : 0;
        s_start[lane] = s_from[lane];
    }
    s_live |= (uint8_t)(1u << lane);
    s_touch[lane] = a->frameNo;
    g_autoHold |= (uint8_t)(1u << lane);
}

void autorec_value(App *a, int param)
{
    if (!auto_param_ok(param)) return;
    int idx = autorec_index(a, param);
    if (idx < 0) return;
    Project *p = &a->proj;
    int lane = auto_find(p, param, idx);
    if (!a->autoRec || !a->tr.playing || a->tr.countIn || !a->proj.songMode) {
        if (lane >= 0 && a->touchHeld) {
            s_touch[lane] = a->frameNo;
            g_autoHold |= (uint8_t)(1u << lane);
        }
        return;
    }
    if (lane < 0) {
        if (auto_count(p) >= DSFL_AUTO_LANES) {
            if (!s_fullWarned) {
                s_fullWarned = 1;
                app_popup(a, "Automation is full", "A beat can have 8 lanes.", "Delete one under the playlist", "to record this knob.");
            }
            return;
        }
        app_lock();
        lane = auto_add(p, param, idx);
        app_unlock();
        if (lane < 0) return;
        char t[16], b[12], m[48];
        autorec_lane_label(p, lane, t, sizeof(t), b, sizeof(b));
        snprintf(m, sizeof(m), "New lane: %s %s", t, b);
        a->plLane = lane;
        a->plPt = -1;
        a->plRows = (lane + 1) * 2;
        app_status(a, m);
    }
    touched(a, lane);
    uint32_t pos = a->tr.pos;
    app_lock();
    auto_record(&p->lane[lane], s_from[lane], pos, auto_read(p, param, idx));
    app_unlock();
    s_from[lane] = pos;
}

void autorec_tick(App *a)
{
    static uint32_t lastMove;
    if (g_autoMoved && a->frameNo - lastMove >= 4) {
        g_autoMoved = 0;
        lastMove = a->frameNo;
        if (!a->touchHeld || a->twParam < 0) {
            a->dirtyTop = 1;
            if (a->view == VIEW_MIXER) a->mixStrips = 0xFFFF;
            if (a->view == VIEW_RACK) a->rackVols = 0xFF;
        }
    }
    if (a->autoRec && !a->tr.playing) {
        a->autoRec = 0;
        s_live = 0;
        app_status(a, "Recording stopped");
        ui_mark_all(a);
    }
    if (a->autoRec && a->tr.playing && a->touchHeld && a->twParam >= 0 && a->twParam != P_PRESET) autorec_value(a, a->twParam);
    if (a->tr.pos < s_lastPos)
        for (int i = 0; i < DSFL_AUTO_LANES; i++) s_from[i] = a->tr.pos ? a->tr.pos - 1 : 0;
    s_lastPos = a->tr.pos;
    uint8_t h = g_autoHold;
    for (int i = 0; i < DSFL_AUTO_LANES; i++)
        if (((h >> i) & 1) && (a->frameNo - s_touch[i] > 12 || !a->autoRec)) {
            h = (uint8_t)(h & (0xFFu ^ (1u << i)));
            tidy_lane(a, i);
        }
    g_autoHold = h;
}

void autorec_format(int param, int v, char *out, int n)
{
    int lo = 0, hi = 127;
    auto_range(param, &lo, &hi);
    switch (param) {
    case P_CH_PAN:
    case P_MIX_PAN:
        if (v) snprintf(out, (size_t)n, "%c%d", v < 0 ? 'L' : 'R', v < 0 ? -v : v);
        else snprintf(out, (size_t)n, "C");
        return;
    case P_CH_PITCH: snprintf(out, (size_t)n, "%+d st", v); return;
    case P_CH_FINE: snprintf(out, (size_t)n, "%+dc", v); return;
    case P_EQ_LO:
    case P_EQ_MID:
    case P_EQ_HI: snprintf(out, (size_t)n, "%+d dB", v); return;
    case P_SWING:
    case P_DLY_FB:
    case P_REV_SIZE:
    case P_REV_DAMP: snprintf(out, (size_t)n, "%d%%", v); return;
    default: snprintf(out, (size_t)n, "%d%%", hi > lo ? (v - lo) * 100 / (hi - lo) : v); return;
    }
}
