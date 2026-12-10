#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "audio_ds.h"
#include "chop.h"
#include "export.h"
#include "storage.h"
#include "ui.h"
#include "views.h"

#define CW_X 4
#define CW_Y 38
#define CW_W 248
#define CW_H 82
#define TOOL_Y 124
#define OUT_Y 150
#define FADE_IN_MS 2
#define FADE_OUT_MS 4

enum { T_HEAR = 0, T_ADD, T_DEL };

static uint32_t s_m[DSFL_SLICES];
static int s_n, s_sel, s_tool, s_drag, s_hear;
static int8_t s_lo[CW_W], s_hi[CW_W];

static const int16_t *mix_data(App *a, uint32_t *fr, uint32_t *rate) { return audio_mix_data(a->sel, fr, rate); }

static uint32_t to_src(App *a, uint32_t mixPos)
{
    uint32_t fr, rate;
    mix_data(a, &fr, &rate);
    uint32_t sf = audio_slice_frames(a->sel);
    return fr ? (uint32_t)((uint64_t)mixPos * sf / fr) : 0;
}

static uint32_t to_mix(App *a, uint32_t src)
{
    uint32_t fr, rate;
    mix_data(a, &fr, &rate);
    uint32_t sf = audio_slice_frames(a->sel);
    return sf ? (uint32_t)((uint64_t)src * fr / sf) : 0;
}

static void overview(App *a)
{
    uint32_t fr, rate;
    const int16_t *d = mix_data(a, &fr, &rate);
    for (int x = 0; x < CW_W; x++) {
        s_lo[x] = s_hi[x] = 0;
        if (!d || !fr) continue;
        uint32_t i0 = (uint32_t)((uint64_t)fr * (uint32_t)x / CW_W), i1 = (uint32_t)((uint64_t)fr * (uint32_t)(x + 1) / CW_W);
        int lo = 0, hi = 0;
        uint32_t stepI = (i1 - i0) / 64 + 1;
        for (uint32_t i = i0; i < i1; i += stepI) {
            int v = d[i] >> 8;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        s_lo[x] = (int8_t)lo;
        s_hi[x] = (int8_t)hi;
    }
}

static void apply(App *a)
{
    Channel *c = &a->proj.ch[a->sel];
    app_lock();
    c->type = CH_SLICER;
    c->nSlices = (uint8_t)s_n;
    for (int i = 0; i < DSFL_SLICES; i++) c->slice[i] = i < s_n ? to_src(a, s_m[i]) : 0;
    if (c->prm[SP_SUS] < 100) {
        c->prm[SP_ATK] = 0;
        c->prm[SP_DEC] = 0;
        c->prm[SP_SUS] = 127;
        c->prm[SP_REL] = 8;
    }
    app_unlock();
    audio_slicer_refresh(a->sel);
}

static void snap_all(App *a)
{
    uint32_t fr, rate;
    const int16_t *d = mix_data(a, &fr, &rate);
    s_m[0] = 0;
    for (int i = 1; i < s_n; i++) s_m[i] = chop_zero(d, fr, s_m[i], rate / 50);
    for (int i = 1; i < s_n; i++)
        for (int j = i; j > 0 && s_m[j] < s_m[j - 1]; j--) {
            uint32_t t = s_m[j];
            s_m[j] = s_m[j - 1];
            s_m[j - 1] = t;
        }
    for (int i = 1; i < s_n; i++)
        if (s_m[i] <= s_m[i - 1] + 64) {
            for (int k = i; k + 1 < s_n; k++) s_m[k] = s_m[k + 1];
            s_n--;
            i--;
        }
}

static void auto_slice(App *a, int mode)
{
    uint32_t fr, rate;
    const int16_t *d = mix_data(a, &fr, &rate);
    if (!d || fr < 256) return;
    s_n = mode ? chop_even(fr, mode, s_m) : chop_detect(d, fr, rate, DSFL_SLICES, s_m);
    snap_all(a);
    s_sel = -1;
    apply(a);
    char m[40];
    snprintf(m, sizeof(m), mode ? "%d even slices" : "%d slices on the hits", s_n);
    app_status(a, m);
}

int chop_can_open(App *a)
{
    const Channel *c = &a->proj.ch[a->sel];
    uint32_t fr, rate;
    return (c->type == CH_SAMPLER || c->type == CH_SLICER) && mix_data(a, &fr, &rate) && fr >= 256;
}

void chop_open(App *a)
{
    if (!chop_can_open(a)) {
        app_status(a, "Chop works on a sampler channel with a sample");
        return;
    }
    const Channel *c = &a->proj.ch[a->sel];
    if (c->type == CH_SLICER && c->nSlices) {
        s_n = c->nSlices > DSFL_SLICES ? DSFL_SLICES : c->nSlices;
        for (int i = 0; i < s_n; i++) s_m[i] = to_mix(a, c->slice[i]);
        s_m[0] = 0;
    } else {
        a->chopOpen = 1;
        auto_slice(a, 8);
    }
    overview(a);
    a->chopOpen = 1;
    a->plugOpen = 0;
    a->tweak = 0;
    a->dd = 0;
    s_sel = -1;
    s_tool = T_HEAR;
    s_drag = 0;
    s_hear = -1;
    app_status(a, "Tap a slice to hear it, drag a line to move it");
    ui_mark_all(a);
}

static int px_of(App *a, uint32_t pos)
{
    uint32_t fr, rate;
    mix_data(a, &fr, &rate);
    return CW_X + (fr ? (int)((uint64_t)pos * CW_W / fr) : 0);
}

static uint32_t pos_of(App *a, int x)
{
    uint32_t fr, rate;
    mix_data(a, &fr, &rate);
    if (x < CW_X) x = CW_X;
    if (x > CW_X + CW_W) x = CW_X + CW_W;
    return (uint32_t)((uint64_t)(x - CW_X) * fr / CW_W);
}

static int slice_at(uint32_t pos)
{
    int i = 0;
    while (i + 1 < s_n && pos >= s_m[i + 1]) i++;
    return i;
}

void chop_draw(App *a, Surf *s)
{
    Channel *c = &a->proj.ch[a->sel];
    char t[48];
    gfx_fill(s, 0, 0, GW, DOCK_Y, C_WIN);
    snprintf(t, sizeof(t), "Chop - %s", c->name);
    ui_titlebar_to(s, t, NULL, GW - 16);
    ui_close(s, GW - 7, 7);

    static const char *k_mode[4] = { "4", "8", "16", "Hits" };
    gfx_text(s, F_SMALL, COL_X, 19, "SLICE", C_TEXT_DIM);
    for (int i = 0; i < 4; i++) ui_button(s, 40 + i * 30, 18, 28, 15, k_mode[i], 0);
    snprintf(t, sizeof(t), "%d slices", s_n);
    gfx_text_r(s, F_SMALL, 248, 19, t, C_ACCENT);

    ui_panel(s, CW_X - 1, CW_Y - 1, CW_W + 2, CW_H + 2);
    int mid = CW_Y + CW_H / 2;
    for (int i = 0; i < s_n; i++) {
        int x0 = px_of(a, s_m[i]), x1 = i + 1 < s_n ? px_of(a, s_m[i + 1]) : CW_X + CW_W;
        if (i & 1) gfx_fill(s, x0, CW_Y, x1 - x0, CW_H, HEXC(0x2A3236));
        if (i == s_hear) gfx_blend(s, x0, CW_Y, x1 - x0, CW_H, C_ACCENT, 3);
    }
    for (int x = 0; x < CW_W; x++) {
        int y0 = mid - s_hi[x] * (CW_H / 2 - 2) / 128, y1 = mid - s_lo[x] * (CW_H / 2 - 2) / 128;
        gfx_vline(s, CW_X + x, y0, y1 - y0 + 1, HEXC(0xE6B36A));
    }
    for (int i = 0; i < s_n; i++) {
        int x = px_of(a, s_m[i]);
        Col lc = i == s_sel ? HEXC(0xFFFFFF) : C_ACCENT;
        if (i) gfx_vline(s, x, CW_Y, CW_H, lc);
        int x1 = i + 1 < s_n ? px_of(a, s_m[i + 1]) : CW_X + CW_W;
        snprintf(t, sizeof(t), "%d", i + 1);
        if (x1 - x >= gfx_text_w(F_SMALL, t) + 3) {
            gfx_fill(s, x + 1, CW_Y + 1, gfx_text_w(F_SMALL, t) + 2, 10, i == s_sel ? HEXC(0xFFFFFF) : C_ACCENT);
            gfx_text(s, F_SMALL, x + 2, CW_Y - 1, t, C_TEXT_DARK);
        }
        if (i) gfx_tri(s, x - 2, CW_Y + CW_H - 4, 5, 3, 2, lc);
    }

    static const char *k_tool[3] = { "Hear", "+ Add", "- Delete" };
    for (int i = 0; i < 3; i++) ui_button(s, COL_X + i * 52, TOOL_Y, 50, 16, k_tool[i], s_tool == i);
    gfx_text(s, F_SMALL, 164, TOOL_Y + 2, "Lines snap to zero", C_TEXT_DIM);

    ui_button(s, COL_X, OUT_Y, 118, 18, "Slices to piano roll", 0);
    ui_button(s, COL_X + 122, OUT_Y, 118, 18, "Slices to channels", 0);
}

static void hear(App *a, int i)
{
    s_hear = i;
    audio_trigger(a->sel, i);
}

static int mk_dir(const char *p)
{
    mkdir(p, 0777);
    struct stat st;
    return stat(p, &st) == 0;
}

static void base_name(App *a, char *out, int n)
{
    const char *src = a->proj.ch[a->sel].name;
    int j = 0;
    for (int i = 0; src[i] && j < n - 1 && j < 12; i++) {
        char ch = src[i];
        out[j++] = (char)(((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) ? ch : '_');
    }
    if (!j) out[j++] = 'c';
    out[j] = 0;
}

static int exists(const char *full)
{
    struct stat st;
    return stat(full, &st) == 0;
}

static void unique_rel(char *rel, int n, const char *fmt, const char *nm)
{
    char full[DSFL_PATH_MAX + 32];
    snprintf(rel, (size_t)n, fmt, nm, "");
    snprintf(full, sizeof(full), "%s/%s", storage_root(), rel);
    for (int k = 2; k < 1000 && exists(full); k++) {
        char suf[8];
        snprintf(suf, sizeof(suf), "_%d", k);
        snprintf(rel, (size_t)n, fmt, nm, suf);
        snprintf(full, sizeof(full), "%s/%s", storage_root(), rel);
    }
}

static int write_faded(const int16_t *d, uint32_t n, uint32_t rate, const char *path)
{
    int16_t *b = (int16_t *)malloc((size_t)n * 2 + 2);
    if (!b) return 0;
    memcpy(b, d, (size_t)n * 2);
    chop_fade(b, n, rate * FADE_IN_MS / 1000, rate * FADE_OUT_MS / 1000);
    int ok = wav_write_mono16(path, b, n, rate);
    free(b);
    return ok;
}

static uint32_t to_ticks(App *a, uint32_t frames, uint32_t rate)
{
    int bpm = a->proj.ch[a->sel].srcBpm ? a->proj.ch[a->sel].srcBpm : a->proj.bpm;
    return rate ? (uint32_t)((uint64_t)frames * (uint32_t)bpm * 96u / 60u / rate) : 0;
}

static void to_piano(App *a)
{
    Project *p = &a->proj;
    int ch = a->sel;
    uint32_t fr, rate;
    const int16_t *d = mix_data(a, &fr, &rate);
    if (!d || !storage_ok()) {
        app_status(a, "No SD card - can't save the chop");
        return;
    }
    char nm[16], rel[DSFL_PATH_MAX], full[DSFL_PATH_MAX + 32];
    base_name(a, nm, sizeof(nm));
    unique_rel(rel, sizeof(rel), "chops/%s_chop%s.wav", nm);
    snprintf(full, sizeof(full), "%s/%s", storage_root(), rel);
    int16_t *b = (int16_t *)malloc((size_t)fr * 2 + 2);
    if (!b) {
        app_status(a, "Out of memory");
        return;
    }
    memcpy(b, d, (size_t)fr * 2);
    for (int i = 0; i < s_n; i++) {
        uint32_t st = s_m[i], en = i + 1 < s_n ? s_m[i + 1] : fr;
        if (en > st) chop_fade(b + st, en - st, rate * FADE_IN_MS / 1000, rate * FADE_OUT_MS / 1000);
    }
    uint32_t keep[DSFL_SLICES];
    int n = s_n;
    memcpy(keep, s_m, sizeof(keep));
    uint16_t srcBpm = p->ch[ch].srcBpm;
    int ok = wav_write_mono16(full, b, fr, rate);
    free(b);
    if (!ok) {
        app_status(a, "Write failed (SD full?)");
        return;
    }
    char keepName[DSFL_NAME_MAX];
    memcpy(keepName, p->ch[ch].name, sizeof(keepName));
    if (!act_load_sample(a, ch, rel)) {
        remove(full);
        return;
    }
    memcpy(p->ch[ch].name, keepName, sizeof(keepName));
    p->ch[ch].srcBpm = srcBpm;
    mix_data(a, &fr, &rate);
    s_n = n;
    memcpy(s_m, keep, sizeof(keep));
    apply(a);

    uint32_t endT = to_ticks(a, fr, rate);
    int steps = (int)((endT + DSFL_TICKS_PER_STEP * 16 - 1) / (DSFL_TICKS_PER_STEP * 16)) * 16;
    if (steps < 16) steps = 16;
    if (steps > DSFL_MAX_STEPS) steps = DSFL_MAX_STEPS;
    int pat = p->curPat, moved = 0;
    if (p->pat[pat].lenSteps < steps) {
        for (int k = 0; k < DSFL_PATTERNS; k++)
            if (k != pat && engine_pattern_empty(p, k)) {
                pat = k;
                moved = 1;
                break;
            }
    }
    app_lock();
    engine_clear_channel(p, pat, ch);
    for (int i = p->noteCount - 1; i >= 0; i--)
        if (p->notes[i].ch == ch && p->notes[i].pat == pat) engine_note_remove(p, i);
    if (moved) {
        p->pat[pat].lenSteps = (uint8_t)steps;
        char cn[DSFL_NAME_MAX];
        memcpy(cn, p->ch[ch].name, sizeof(cn));
        cn[DSFL_NAME_MAX - 1] = 0;
        snprintf(p->pat[pat].name, sizeof(p->pat[pat].name), "%s", cn);
    }
    uint32_t lim = (uint32_t)p->pat[pat].lenSteps * DSFL_TICKS_PER_STEP;
    int placed = 0;
    for (int i = 0; i < s_n; i++) {
        uint32_t st = to_ticks(a, s_m[i], rate), en = to_ticks(a, i + 1 < s_n ? s_m[i + 1] : fr, rate);
        st = (st + 3) / 6 * 6;
        if (st >= lim) break;
        Note nt;
        memset(&nt, 0, sizeof(nt));
        nt.start = (uint16_t)st;
        nt.len = (uint16_t)(en > st + 6 ? en - st : 6);
        nt.key = (uint8_t)(DSFL_ROOT_KEY + i);
        nt.vel = 100;
        nt.ch = (uint8_t)ch;
        nt.pat = (uint8_t)pat;
        if (engine_note_add(p, &nt) >= 0) placed++;
    }
    engine_rebuild_cache(p);
    app_unlock();
    char m[64];
    if (moved) snprintf(m, sizeof(m), "%d slices on C5 up, in pattern \"%.11s\"", s_n, p->pat[pat].name);
    else snprintf(m, sizeof(m), "%d slices on keys C5 up, %d notes placed", s_n, placed);
    a->chopOpen = 0;
    if (moved) act_set_pattern(a, pat);
    act_set_view(a, VIEW_PIANO);
    app_status(a, m);
    ui_mark_all(a);
}

static void to_channels(App *a)
{
    Project *p = &a->proj;
    int src = a->sel;
    uint32_t fr, rate;
    const int16_t *d = mix_data(a, &fr, &rate);
    if (!d || !storage_ok()) {
        app_status(a, "No SD card - can't save the slices");
        return;
    }
    int room = DSFL_CHANNELS - p->numChannels;
    if (room < s_n) {
        char l1[44], l2[44];
        snprintf(l1, sizeof(l1), "This chop needs %d channels,", s_n);
        snprintf(l2, sizeof(l2), "the rack has room for %d.", room);
        app_popup(a, "Not enough channels", l1, l2, "Delete some, or use fewer slices.");
        return;
    }
    char nm[16], dir[DSFL_PATH_MAX], rel[DSFL_PATH_MAX], full[DSFL_PATH_MAX + 40];
    base_name(a, nm, sizeof(nm));
    char sub[DSFL_PATH_MAX];
    unique_rel(sub, sizeof(sub), "chops/%s%s", nm);
    if (snprintf(dir, sizeof(dir), "%s/%s", storage_root(), sub) >= (int)sizeof(dir) || !mk_dir(dir)) {
        app_status(a, "Can't make the chops folder");
        return;
    }
    uint32_t pos[DSFL_SLICES];
    int n = s_n;
    memcpy(pos, s_m, sizeof(pos));
    char srcName[DSFL_NAME_MAX];
    memcpy(srcName, p->ch[src].name, sizeof(srcName));
    for (int i = 0; i < n; i++) {
        uint32_t st = pos[i], en = i + 1 < n ? pos[i + 1] : fr;
        int fits = snprintf(rel, sizeof(rel), "%s/%s_%02d.wav", sub, nm, i + 1) < (int)sizeof(rel);
        fits = fits && snprintf(full, sizeof(full), "%s/%s", storage_root(), rel) < (int)sizeof(full);
        d = mix_data(a, &fr, &rate);
        if (en <= st || !fits || !write_faded(d + st, en - st, rate, full)) {
            for (int k = 0; k <= i; k++) {
                if (snprintf(rel, sizeof(rel), "%s/%s_%02d.wav", sub, nm, k + 1) < (int)sizeof(rel) &&
                        snprintf(full, sizeof(full), "%s/%s", storage_root(), rel) < (int)sizeof(full))
                    remove(full);
            }
            remove(dir);
            app_status(a, en <= st ? "A slice is empty: move the lines apart" : "Write failed (SD full?)");
            return;
        }
    }
    int pat = p->curPat, first = p->numChannels, made = 0, stepOf[DSFL_SLICES];
    for (int i = 0; i < n; i++) stepOf[i] = (int)((to_ticks(a, pos[i], rate) + DSFL_TICKS_PER_STEP / 2) / DSFL_TICKS_PER_STEP);
    for (int i = 0; i < n; i++) {
        int ch = act_add_channel(a, CH_SAMPLER, KIT_PERC);
        if (ch < 0) break;
        if (snprintf(rel, sizeof(rel), "%s/%s_%02d.wav", sub, nm, i + 1) >= (int)sizeof(rel) || !act_load_sample(a, ch, rel)) {
            app_lock();
            engine_channel_delete(p, ch);
            app_unlock();
            audio_channels_shifted(ch);
            break;
        }
        char cn[24];
        snprintf(cn, sizeof(cn), "%.4s %d", srcName, i + 1);
        memcpy(p->ch[ch].name, cn, DSFL_NAME_MAX - 1);
        p->ch[ch].name[DSFL_NAME_MAX - 1] = 0;
        app_lock();
        p->ch[ch].kit = KIT_NONE;
        p->ch[ch].mixTrack = p->ch[src].mixTrack;
        int step = stepOf[i];
        if (step < p->pat[pat].lenSteps && !p->notesIn[pat][ch]) {
            p->pat[pat].steps[ch][step].on = 1;
            p->pat[pat].steps[ch][step].vel = 100;
        }
        app_unlock();
        made++;
    }
    app_lock();
    p->ch[src].mute = 1;
    app_unlock();
    char m[64];
    if (made < n) snprintf(m, sizeof(m), "Out of memory after %d of %d slices", made, n);
    else snprintf(m, sizeof(m), "%d channels made, %.7s muted", made, srcName);
    app_status(a, m);
    a->chopOpen = 0;
    act_select_channel(a, first);
    act_set_view(a, VIEW_RACK);
    ui_mark_all(a);
}

void chop_input(App *a, Input *in)
{
    if (in->down & (KEY_B | KEY_X)) {
        a->chopOpen = 0;
        app_status(a, "Chop kept: the channel is a slicer now");
        ui_mark_all(a);
        return;
    }
    if ((in->down & KEY_Y) && s_sel > 0) {
        for (int k = s_sel; k + 1 < s_n; k++) s_m[k] = s_m[k + 1];
        s_n--;
        s_sel = -1;
        apply(a);
        a->dirtyBot = 1;
        return;
    }
    if (in->tup) {
        if (s_drag) {
            uint32_t fr, rate;
            const int16_t *d = mix_data(a, &fr, &rate);
            if (s_sel > 0 && s_sel < s_n) {
                uint32_t z = chop_zero(d, fr, s_m[s_sel], rate / 50), lo = s_m[s_sel - 1] + 64;
                uint32_t hi = s_sel + 1 < s_n ? s_m[s_sel + 1] - 64 : fr - 64;
                if (z >= lo && z <= hi) s_m[s_sel] = z;
            }
            apply(a);
            if (s_sel >= 0) hear(a, s_sel);
        }
        s_drag = 0;
        a->dirtyBot = 1;
        return;
    }
    int x = in->tx, y = in->ty;
    if (in->tdown) {
        if (y < TITLE_H && x >= GW - 16) {
            a->chopOpen = 0;
            app_status(a, "Chop kept: the channel is a slicer now");
            ui_mark_all(a);
            return;
        }
        if (y >= 18 && y < 34 && x >= 40 && x < 160) {
            static const int k_modes[4] = { 4, 8, 16, 0 };
            auto_slice(a, k_modes[(x - 40) / 30 > 3 ? 3 : (x - 40) / 30]);
            a->dirtyBot = 1;
            return;
        }
        if (y >= TOOL_Y && y < TOOL_Y + 16 && x >= COL_X && x < COL_X + 156) {
            s_tool = (x - COL_X) / 52;
            static const char *k_msg[3] = { "Tap a slice to hear it", "Tap the wave to add a line", "Tap a line to delete it" };
            app_status(a, k_msg[s_tool]);
            a->dirtyBot = 1;
            return;
        }
        if (y >= OUT_Y && y < OUT_Y + 18) {
            if (x >= COL_X && x < COL_X + 118) to_piano(a);
            else if (x >= COL_X + 122 && x < COL_X + 240) to_channels(a);
            return;
        }
        if (y >= CW_Y && y < CW_Y + CW_H) {
            int best = -1, bd = 6;
            for (int i = 1; i < s_n; i++) {
                int dx = abs(px_of(a, s_m[i]) - x);
                if (dx <= bd) {
                    bd = dx;
                    best = i;
                }
            }
            uint32_t pos = pos_of(a, x);
            if (s_tool == T_DEL) {
                if (best > 0) {
                    for (int k = best; k + 1 < s_n; k++) s_m[k] = s_m[k + 1];
                    s_n--;
                    s_sel = -1;
                    apply(a);
                } else app_status(a, "Tap right on a line to delete it");
            } else if (s_tool == T_ADD && best < 0) {
                uint32_t fr, rate;
                const int16_t *d = mix_data(a, &fr, &rate);
                int k = chop_add(s_m, s_n, DSFL_SLICES, chop_zero(d, fr, pos, rate / 50));
                if (k < 0) app_status(a, "16 slices is the most");
                else {
                    s_n++;
                    s_sel = k;
                    apply(a);
                    hear(a, k);
                }
            } else if (best > 0) {
                s_sel = best;
                s_drag = 1;
            } else {
                s_sel = -1;
                hear(a, slice_at(pos));
            }
            a->dirtyBot = 1;
        }
        return;
    }
    if (s_drag && in->touching && s_sel > 0 && s_sel < s_n) {
        uint32_t pos = pos_of(a, x), lo = s_m[s_sel - 1] + 128;
        uint32_t fr, rate;
        mix_data(a, &fr, &rate);
        uint32_t hi = s_sel + 1 < s_n ? s_m[s_sel + 1] - 128 : fr - 128;
        if (pos < lo) pos = lo;
        if (pos > hi) pos = hi;
        if (pos != s_m[s_sel]) {
            s_m[s_sel] = pos;
            a->dirtyBot = 1;
        }
    }
}
