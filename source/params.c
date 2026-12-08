#include <stdio.h>
#include <string.h>

#include "audio_ds.h"
#include "automation.h"
#include "instr.h"
#include "ui.h"
#include "views.h"

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static const int k_snaps[7] = { 6, 12, 16, 24, 32, 48, 96 };

int ch_bank(const Channel *c) { return c->type == CH_ROMPLER ? audio_bank_of(c->samplePath, NULL) : -1; }

const char *chan_type_name(const Channel *c)
{
    int b = ch_bank(c);
    if (b >= 0) return audio_bank_name(b);
    switch (c->type) {
    case CH_SYNTH: return "DS Synth";
    case CH_ROMPLER: return "DS Rompler";
    case CH_SLICER: return "Slicer";
    case CH_DRAW: return "Wave Draw";
    case CH_SYRUM: return "Syrum";
    default: return "Sampler";
    }
}

int preset_count(App *a, int ch)
{
    const Channel *c = &a->proj.ch[ch];
    if (c->type == CH_DRAW || c->type == CH_SYRUM) return 1;
    int b = ch_bank(c);
    if (b >= 0) return audio_bank_size(b);
    return c->type == CH_SYNTH ? instr_synth_menu_count() : c->type == CH_ROMPLER ? instr_rom_count() + audio_rom_pack_count() : 1;
}

const char *preset_name(App *a, int ch, int i)
{
    const Channel *c = &a->proj.ch[ch];
    if (c->type == CH_SYNTH) return instr_synth(instr_synth_at(i))->name;
    if (c->type == CH_SLICER) return "Slicer";
    if (c->type == CH_DRAW) return "Drawn wave";
    if (c->type == CH_SYRUM) return a->proj.syrum[0] ? (const char *)a->proj.syrum : "Syrum";
    int b = ch_bank(c);
    if (b >= 0) return audio_bank_inst(b, i);
    if (c->type == CH_ROMPLER) return i < instr_rom_count() ? instr_rom(i)->name : audio_rom_pack_name(i - instr_rom_count());
    return "Sampler";
}

static int cur_preset(App *a)
{
    const Channel *c = &a->proj.ch[a->sel];
    if (c->type == CH_ROMPLER && c->samplePath[0]) {
        int inst, b = audio_bank_of(c->samplePath, &inst);
        if (b >= 0) return inst >= 0 ? inst : 0;
    }
    if (c->type == CH_ROMPLER && c->samplePath[0])
        for (int i = 0; i < audio_rom_pack_count(); i++)
            if (!strcmp(audio_rom_pack_name(i), c->samplePath)) return instr_rom_count() + i;
    if (c->type == CH_SYNTH) return instr_synth_pos(c->preset);
    return c->preset;
}

int view_params(App *a, int *o)
{
    int n = 0;
    const Channel *c = &a->proj.ch[a->sel];
    switch (a->view) {
    case VIEW_PLAYLIST:
        o[n++] = P_BPM;
        o[n++] = P_SWING;
        break;
    case VIEW_RACK: {
        (void)c;
        Ctl k[16];
        int m = plugin_ctls(a, k);
        for (int i = 0; i < m; i++) o[n++] = k[i].p;
        o[n++] = P_BPM;
        break;
    }
    case VIEW_PIANO:
        o[n++] = P_BPM;
        o[n++] = P_NOTE_VEL;
        o[n++] = P_NOTE_LEN;
        o[n++] = P_SNAP;
        break;
    case VIEW_MIXER:
        if (a->mixSel == 0) {
            o[n++] = P_MIX_VOL;
            o[n++] = P_CLIP_THRES;
            o[n++] = P_CLIP_POST;
            o[n++] = P_REV_SIZE;
            o[n++] = P_REV_DAMP;
            o[n++] = P_DLY_TIME;
            o[n++] = P_DLY_FB;
        } else {
            o[n++] = P_MIX_VOL;
            o[n++] = P_MIX_PAN;
            o[n++] = P_EQ_LO;
            o[n++] = P_EQ_MID;
            o[n++] = P_EQ_HI;
            o[n++] = P_MIX_SEND;
            o[n++] = P_MIX_REV;
            o[n++] = P_MIX_DUCK;
            o[n++] = P_MIX_DUCK_AMT;
            o[n++] = P_MIX_DUCK_REL;
        }
        break;
    default: o[n++] = P_BPM; break;
    }
    return n;
}

static void pi_set(ParamInfo *pi, const char *label, int val, int min, int max, int bip)
{
    snprintf(pi->label, sizeof(pi->label), "%s", label);
    pi->val = val;
    pi->min = min;
    pi->max = max;
    pi->bipolar = bip;
    snprintf(pi->text, sizeof(pi->text), "%d", val);
}

void param_info(App *a, int p, ParamInfo *pi)
{
    Project *pr = &a->proj;
    Channel *c = &pr->ch[a->sel];
    MixTrack *m = &pr->mix[a->mixSel];
    memset(pi, 0, sizeof(*pi));
    switch (p) {
    case P_BPM: pi_set(pi, "TEMPO", pr->bpm, DSFL_BPM_MIN, DSFL_BPM_MAX, 0); break;
    case P_SWING:
        pi_set(pi, "SWING", pr->swing, 0, DSFL_SWING_MAX, 0);
        sprintf(pi->text, "%d%%", pr->swing);
        break;
    case P_CH_VOL:
        pi_set(pi, "VOLUME", c->vol, 0, 127, 0);
        sprintf(pi->text, "%d%%", c->vol * 100 / 127);
        break;
    case P_CH_PAN:
        pi_set(pi, "PAN", c->pan, -64, 63, 1);
        if (c->pan) sprintf(pi->text, "%c%d", c->pan < 0 ? 'L' : 'R', c->pan < 0 ? -c->pan : c->pan);
        else strcpy(pi->text, "C");
        break;
    case P_CH_PITCH:
        pi_set(pi, "PITCH", c->pitch, -24, 24, 1);
        sprintf(pi->text, "%+d st", c->pitch);
        break;
    case P_CH_FINE:
        pi_set(pi, "FINE", c->fine, -50, 50, 1);
        sprintf(pi->text, "%+dc", c->fine);
        break;
    case P_CH_DRIVE:
        pi_set(pi, "DRIVE", c->drive, 0, 127, 0);
        if (c->drive) sprintf(pi->text, "%d%%", c->drive * 100 / 127);
        else strcpy(pi->text, "off");
        break;
    case P_MIX_DUCK: {
        int src = m->duckSrc > pr->numChannels ? 0 : m->duckSrc;
        pi_set(pi, "DUCK", src, 0, pr->numChannels, 0);
        snprintf(pi->text, sizeof(pi->text), "%s", src ? pr->ch[src - 1].name : "off");
        break;
    }
    case P_MIX_DUCK_AMT:
        pi_set(pi, "AMT", m->duckAmt, 0, 127, 0);
        sprintf(pi->text, "%d%%", m->duckAmt * 100 / 127);
        break;
    case P_MIX_DUCK_REL: {
        int rel = m->duckRel ? m->duckRel : 70;
        pi_set(pi, "REL", rel, 30, 110, 0);
        int ms = 1 << (rel / 10);
        ms = ms * (10 + rel % 10 * 10 / 14) / 10;
        sprintf(pi->text, "%d ms", ms);
        break;
    }
    case P_CH_FX: pi_set(pi, "MIXER", c->mixTrack, 0, DSFL_MIX_INSERTS, 0); break;
    case P_PAT_LEN: pi_set(pi, "STEPS", pr->pat[pr->curPat].lenSteps, 16, DSFL_MAX_STEPS, 0); break;
    case P_NOTE_VEL:
    case P_NOTE_LEN: {
        int has = a->prSel >= 0 && a->prSel < pr->noteCount;
        const Note *n = has ? &pr->notes[a->prSel] : NULL;
        if (p == P_NOTE_VEL) {
            pi_set(pi, "VEL", n ? n->vel : 100, 1, 127, 0);
            if (!n) strcpy(pi->text, "-");
        } else {
            pi_set(pi, "LENGTH", n ? n->len : a->prLastLen, a->prSnap, DSFL_MAX_STEPS * DSFL_TICKS_PER_STEP, 0);
            if (n) sprintf(pi->text, "%d.%02d st", n->len / DSFL_TICKS_PER_STEP, n->len % DSFL_TICKS_PER_STEP * 100 / DSFL_TICKS_PER_STEP);
            else strcpy(pi->text, "-");
        }
        break;
    }
    case P_SNAP: {
        int i = 0;
        while (i < 6 && k_snaps[i] != a->prSnap) i++;
        pi_set(pi, "SNAP", i, 0, 6, 0);
        strcpy(pi->text, snap_name(a->prSnap));
        break;
    }
    case P_MIX_VOL:
        pi_set(pi, a->mixSel ? "VOL" : "MASTER", m->vol, 0, 127, 0);
        sprintf(pi->text, "%d%%", m->vol * 100 / 100);
        break;
    case P_MIX_PAN:
        pi_set(pi, "PAN", m->pan, -64, 63, 1);
        if (m->pan) sprintf(pi->text, "%c%d", m->pan < 0 ? 'L' : 'R', m->pan < 0 ? -m->pan : m->pan);
        else strcpy(pi->text, "C");
        break;
    case P_MIX_SEND:
        pi_set(pi, "DELAY", m->send, 0, 127, 0);
        sprintf(pi->text, "%d%%", m->send * 100 / 127);
        break;
    case P_MIX_REV:
        pi_set(pi, "VERB", m->rev, 0, 127, 0);
        sprintf(pi->text, "%d%%", m->rev * 100 / 127);
        break;
    case P_DLY_TIME:
        pi_set(pi, "TIME", pr->delayTime, 0, DELAY_TIMES - 1, 0);
        strcpy(pi->text, engine_delay_name(pr->delayTime));
        break;
    case P_DLY_FB:
        pi_set(pi, "FDBK", pr->delayFb, 0, 90, 0);
        sprintf(pi->text, "%d%%", pr->delayFb);
        break;
    case P_REV_SIZE:
        pi_set(pi, "SIZE", pr->revSize, 0, 100, 0);
        sprintf(pi->text, "%d%%", pr->revSize);
        break;
    case P_REV_DAMP:
        pi_set(pi, "DAMP", pr->revDamp, 0, 100, 0);
        sprintf(pi->text, "%d%%", pr->revDamp);
        break;
    case P_CLIP_THRES:
        pi_set(pi, "THRES", pr->clipThresh, 5, 100, 0);
        sprintf(pi->text, "%d%%", pr->clipThresh);
        break;
    case P_CLIP_POST:
        pi_set(pi, "POST", pr->clipPost, 0, 100, 0);
        sprintf(pi->text, "%d%%", pr->clipPost);
        break;
    case P_EQ_LO:
    case P_EQ_MID:
    case P_EQ_HI: {
        static const char *l[3] = { "LOW", "MID", "HIGH" };
        int k = p - P_EQ_LO;
        pi_set(pi, l[k], m->eq[k], -12, 12, 1);
        sprintf(pi->text, "%+d dB", m->eq[k]);
        break;
    }
    case P_SYR_CUT:
    case P_SYR_RES:
    case P_SYR_WT:
    case P_SYR_VERB: {
        static const char *l[4] = { "CUTOFF", "RESO", "WT POS", "REVERB" };
        int v = auto_read(pr, p, a->sel);
        pi_set(pi, l[p - P_SYR_CUT], v, 0, 127, 0);
        sprintf(pi->text, "%d%%", v * 100 / 127);
        break;
    }
    case P_PRESET: {
        int n = preset_count(a, a->sel), i = a->twParam == P_PRESET ? a->twPreview : a->presetPend >= 0 ? a->presetPend : cur_preset(a);
        pi_set(pi, c->type == CH_ROMPLER ? "SOUND" : "PRESET", i, 0, n - 1, 0);
        snprintf(pi->text, sizeof(pi->text), "%s", preset_name(a, a->sel, i));
        break;
    }
    default:
        if (p >= P_SYN0 && p < P_SYN0 + SP_COUNT) {
            static const char *l[SP_COUNT] = { "OSC 1", "OSC 2", "OCT", "DETUNE", "LEVEL", "CUTOFF", "RESO", "ENV", "ATK", "DEC", "SUS",
                "REL" };
            int k = p - P_SYN0, v = c->prm[k];
            if (k == SP_OSC1 || k == SP_OSC2) {
                pi_set(pi, l[k], v, 0, 4, 0);
                strcpy(pi->text, instr_wave_name(v));
            } else if (k == SP_OCT2) {
                pi_set(pi, l[k], v, 0, 4, 1);
                sprintf(pi->text, "%+d oct", v - 2);
            } else if (k == SP_DETUNE) {
                pi_set(pi, l[k], v, 0, 127, 1);
                sprintf(pi->text, "%+dc", (v - 64) * 50 / 64);
            } else {
                pi_set(pi, (k == SP_CUT && c->type != CH_SYNTH) ? "TONE" : l[k], v, 0, 127, 0);
                sprintf(pi->text, "%d%%", v * 100 / 127);
            }
        }
        break;
    }
}

void param_set(App *a, int p, int val)
{
    Project *pr = &a->proj;
    Channel *c = &pr->ch[a->sel];
    MixTrack *m = &pr->mix[a->mixSel];
    ParamInfo pi;
    param_info(a, p, &pi);
    val = clampi(val, pi.min, pi.max);
    switch (p) {
    case P_BPM: pr->bpm = (uint16_t)val; break;
    case P_SWING: pr->swing = (uint8_t)val; break;
    case P_CH_VOL: c->vol = (uint8_t)val; break;
    case P_CH_PAN: c->pan = (int8_t)val; break;
    case P_CH_PITCH:
        c->pitch = (int8_t)val;
        if (!a->tr.playing) act_audition(a, a->sel, 0);
        break;
    case P_CH_DRIVE: c->drive = (uint8_t)val; break;
    case P_CH_FINE:
        c->fine = (int8_t)val;
        if (!a->tr.playing) act_audition(a, a->sel, 0);
        break;
    case P_MIX_DUCK:
        if (a->mixSel) {
            app_lock();
            m->duckSrc = (uint8_t)val;
            if (val && !m->duckAmt) m->duckAmt = 90;
            if (!m->duckRel) m->duckRel = 70;
            app_unlock();
        }
        break;
    case P_MIX_DUCK_AMT:
        if (a->mixSel) m->duckAmt = (uint8_t)val;
        break;
    case P_MIX_DUCK_REL:
        if (a->mixSel) m->duckRel = (uint8_t)val;
        break;
    case P_CH_FX: c->mixTrack = (uint8_t)val; break;
    case P_PAT_LEN:
        pr->pat[pr->curPat].lenSteps = (uint8_t)(val / 16 * 16);
        if (a->rackPage * 16 >= val) a->rackPage = 0;
        break;
    case P_NOTE_VEL:
    case P_NOTE_LEN:
        if (a->prSel >= 0 && a->prSel < pr->noteCount) {
            Note *n = &pr->notes[a->prSel];
            app_lock();
            if (p == P_NOTE_VEL) n->vel = (uint8_t)val;
            else n->len = (uint16_t)(val / a->prSnap * a->prSnap > 0 ? val / a->prSnap * a->prSnap : a->prSnap);
            app_unlock();
            if (p == P_NOTE_LEN) a->prLastLen = n->len;
        }
        break;
    case P_SNAP: a->prSnap = k_snaps[val]; break;
    case P_MIX_VOL: m->vol = (uint8_t)val; break;
    case P_MIX_PAN:
        if (a->mixSel) m->pan = (int8_t)val;
        break;
    case P_MIX_SEND:
        if (a->mixSel) m->send = (uint8_t)val;
        break;
    case P_MIX_REV:
        if (a->mixSel) m->rev = (uint8_t)val;
        break;
    case P_DLY_TIME: pr->delayTime = (uint8_t)val; break;
    case P_DLY_FB: pr->delayFb = (uint8_t)val; break;
    case P_REV_SIZE: pr->revSize = (uint8_t)val; break;
    case P_REV_DAMP: pr->revDamp = (uint8_t)val; break;
    case P_CLIP_THRES:
        pr->clipThresh = (uint8_t)val;
        audio_update_clipper();
        break;
    case P_CLIP_POST:
        pr->clipPost = (uint8_t)val;
        audio_update_clipper();
        break;
    case P_EQ_LO:
    case P_EQ_MID:
    case P_EQ_HI:
        if (a->mixSel) m->eq[p - P_EQ_LO] = (int8_t)val;
        break;
    case P_PRESET:
        if (val != cur_preset(a)) act_set_preset(a, a->sel, val);
        break;
    case P_SYR_CUT:
    case P_SYR_RES:
    case P_SYR_WT:
    case P_SYR_VERB:
        app_lock();
        auto_write(pr, p, a->sel, val);
        if (g_autoSyrum) g_autoSyrum(auto_syrum_id(p), val);
        app_unlock();
        break;
    default:
        if (p >= P_SYN0 && p < P_SYN0 + SP_COUNT) c->prm[p - P_SYN0] = (uint8_t)val;
        break;
    }
    autorec_value(a, p);
    if (p >= P_SYN0 && p < P_SYN0 + SP_COUNT) a->dirtyTop = 1;
    else if (a->view == VIEW_MIXER && (p == P_MIX_VOL || p == P_MIX_PAN || p == P_MIX_SEND || p == P_MIX_REV ||
                                              (p >= P_EQ_LO && p <= P_EQ_HI) || (p >= P_MIX_DUCK && p <= P_MIX_DUCK_REL))) {
        a->mixStrips |= (uint16_t)(1u << a->mixSel);
        a->dirtyTop = 1;
    } else ui_mark_all(a);
}

int param_valid(App *a, int p)
{
    int l[MAX_VIEW_PARAMS], n = view_params(a, l);
    for (int i = 0; i < n; i++)
        if (l[i] == p) return 1;
    return 0;
}

void param_next(App *a)
{
    int l[MAX_VIEW_PARAMS], n = view_params(a, l), i = 0;
    while (i < n && l[i] != a->param) i++;
    a->param = (i >= n - 1) ? l[0] : l[i + 1];
}

void ui_param_adjust(App *a, int dir, int big)
{
    ParamInfo pi;
    param_info(a, a->param, &pi);
    int range = pi.max - pi.min, step;
    if (a->param == P_BPM) step = big ? 10 : 1;
    else if (range <= 24 || a->param == P_PRESET) step = big ? 3 : 1;
    else if (range <= 100) step = big ? 10 : 2;
    else step = big ? 16 : 4;
    if (a->param == P_PRESET) {
        ui_preset_step(a, dir);
        return;
    }
    param_set(a, a->param, pi.val + dir * step);
}

static int s_pendCh = -1;
void ui_preset_step(App *a, int dir)
{
    ParamInfo pi;
    param_info(a, P_PRESET, &pi);
    int v = pi.val + dir;
    if (v < pi.min) v = pi.max;
    if (v > pi.max) v = pi.min;
    int t = a->proj.ch[a->sel].type;
    if (t != CH_ROMPLER) {
        a->presetPend = -1;
        param_set(a, P_PRESET, v);
        return;
    }
    a->presetPend = v;
    a->presetPendT = 10;
    s_pendCh = a->sel;
    ui_mark_all(a);
}

void preset_tick(App *a)
{
    if (a->presetPend < 0) return;
    if (a->sel != s_pendCh) {
        a->presetPend = -1;
        ui_mark_all(a);
        return;
    }
    if (--a->presetPendT > 0) return;
    int v = a->presetPend;
    a->presetPend = -1;
    param_set(a, P_PRESET, v);
}
