#include "automation.h"
#include "param_ids.h"
#include "syrum/synth.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

volatile uint8_t g_autoHold;
volatile uint8_t g_autoMoved;
void (*g_autoSyrum)(int id, int v);

#define SYR_P_OFF offsetof(SyrPatch, p)

typedef struct {
    uint8_t param;
    int8_t lo;
    uint8_t hi;
    uint8_t kind;
    const char *name;
} AutoDef;

enum { K_GLOBAL, K_CH, K_MIX };

static const AutoDef k_defs[] = {
    { P_SWING, 0, DSFL_SWING_MAX, K_GLOBAL, "SWING" },
    { P_DLY_FB, 0, 90, K_GLOBAL, "D.FDBK" },
    { P_REV_SIZE, 0, 100, K_GLOBAL, "V.SIZE" },
    { P_REV_DAMP, 0, 100, K_GLOBAL, "V.DAMP" },
    { P_CH_VOL, 0, 127, K_CH, "VOL" },
    { P_CH_PAN, -64, 63, K_CH, "PAN" },
    { P_CH_PITCH, -24, 24, K_CH, "PITCH" },
    { P_CH_FINE, -50, 50, K_CH, "FINE" },
    { P_CH_DRIVE, 0, 127, K_CH, "DRIVE" },
    { P_SYN0 + SP_DETUNE, 0, 127, K_CH, "DET" },
    { P_SYN0 + SP_MIX, 0, 127, K_CH, "MIX" },
    { P_SYN0 + SP_CUT, 0, 127, K_CH, "CUT" },
    { P_SYN0 + SP_RES, 0, 127, K_CH, "RES" },
    { P_SYN0 + SP_ENV, 0, 127, K_CH, "ENV" },
    { P_SYN0 + SP_ATK, 0, 127, K_CH, "ATK" },
    { P_SYN0 + SP_DEC, 0, 127, K_CH, "DEC" },
    { P_SYN0 + SP_SUS, 0, 127, K_CH, "SUS" },
    { P_SYN0 + SP_REL, 0, 127, K_CH, "REL" },
    { P_SYR_CUT, 0, 127, K_GLOBAL, "CUT" },
    { P_SYR_RES, 0, 127, K_GLOBAL, "RES" },
    { P_SYR_WT, 0, 127, K_GLOBAL, "WT" },
    { P_SYR_VERB, 0, 127, K_GLOBAL, "VERB" },
    { P_MIX_VOL, 0, 127, K_MIX, "VOL" },
    { P_MIX_PAN, -64, 63, K_MIX, "PAN" },
    { P_MIX_SEND, 0, 127, K_MIX, "DELAY" },
    { P_MIX_REV, 0, 127, K_MIX, "VERB" },
    { P_EQ_LO, -12, 12, K_MIX, "LOW" },
    { P_EQ_MID, -12, 12, K_MIX, "MID" },
    { P_EQ_HI, -12, 12, K_MIX, "HIGH" },
};
#define N_DEFS ((int)(sizeof(k_defs) / sizeof(k_defs[0])))

static AutoDef k_syr[NP];
static char k_syrName[NP][12];
static uint8_t k_syrOk[NP];
static int k_syrReady;

static int syr_section(int id, const char **pre)
{
    if (id < P_B_ON) *pre = "A ";
    else if (id < P_F_ON) *pre = "B ";
    else if (id < P_E1_A) *pre = "F ";
    else if (id < P_E2_A) *pre = "E1 ";
    else if (id < P_L1_SHAPE) *pre = "E2 ";
    else if (id < P_L2_SHAPE) *pre = "L1 ";
    else if (id < P_D_MODE) *pre = "L2 ";
    else if (id < P_DL_TIME) *pre = "D ";
    else if (id < P_RV_SIZE) *pre = "DL ";
    else if (id < P_POLY) *pre = "RV ";
    else *pre = "";
    return 1;
}

void auto_init(void)
{
    if (k_syrReady) return;
    for (int id = 0; id < NP; id++) {
        const SyrParamInfo *s = &g_syrParams[id];
        k_syrOk[id] = s->fmt != PF_LIST && s->fmt != PF_ONOFF && id != P_POLY && id != P_A_TBL && id != P_B_TBL;
        const char *pre;
        syr_section(id, &pre);
        static const char *const k_short[][2] = { { "CUTOFF", "CUT" }, { "ATTACK", "ATK" }, { "DECAY", "DEC" }, { "SUSTAIN", "SUS" },
            { "RELEASE", "REL" }, { "AMOUNT", "AMT" }, { "FEEDBK", "FDBK" }, { "DETUNE", "DET" }, { "BLEND", "BLND" }, { "LEVEL", "LVL" },
            { "PHASE", "PHS" }, { "DEPTH", "DPTH" }, { "DRIVE", "DRV" }, { "WIDTH", "WID" }, { "MASTER", "VOL" }, { "GLIDE", "GLID" },
            { "VOICES", "VOX" }, { "UNISON", "UNI" }, { "WT POS", "WT" } };
        const char *src = s->label;
        for (size_t k = 0; k < sizeof(k_short) / sizeof(k_short[0]); k++)
            if (!strcmp(src, k_short[k][0])) src = k_short[k][1];
        char lab[8];
        snprintf(lab, sizeof(lab), "%.5s", src);
        snprintf(k_syrName[id], sizeof(k_syrName[id]), "%s%s", pre, lab);
        k_syr[id] = (AutoDef){ (uint8_t)(P_SYR_X0 + id), s->min, (uint8_t)s->max, K_GLOBAL, k_syrName[id] };
    }
    k_syrReady = 1;
}

static const AutoDef *def_of(int param)
{
    if (param >= P_SYR_X0 && param < P_SYR_X0 + NP) {
        if (!k_syrReady) auto_init();
        return k_syrOk[param - P_SYR_X0] ? &k_syr[param - P_SYR_X0] : NULL;
    }
    for (int i = 0; i < N_DEFS; i++)
        if (k_defs[i].param == param) return &k_defs[i];
    return NULL;
}

int auto_syrum_param(int id)
{
    switch (id) {
    case P_F_CUT: return P_SYR_CUT;
    case P_F_RES: return P_SYR_RES;
    case P_A_WT: return P_SYR_WT;
    case P_RV_MIX: return P_SYR_VERB;
    default: return id >= 0 && id < NP && def_of(P_SYR_X0 + id) ? P_SYR_X0 + id : -1;
    }
}

int auto_param_ok(int param) { return def_of(param) != NULL; }

int auto_per_channel(int param)
{
    const AutoDef *d = def_of(param);
    return d ? d->kind : -1;
}

int auto_range(int param, int *min, int *max)
{
    const AutoDef *d = def_of(param);
    if (!d) return 0;
    *min = d->lo;
    *max = d->hi;
    return 1;
}

const char *auto_param_name(int param)
{
    const AutoDef *d = def_of(param);
    return d ? d->name : "?";
}

int auto_syrum_id(int param)
{
    switch (param) {
    case P_SYR_CUT: return P_F_CUT;
    case P_SYR_RES: return P_F_RES;
    case P_SYR_WT: return P_A_WT;
    case P_SYR_VERB: return P_RV_MIX;
    default: return param >= P_SYR_X0 && param < P_SYR_X0 + NP ? param - P_SYR_X0 : -1;
    }
}

static int idx_ok(int kind, int idx) { return kind == K_GLOBAL || (kind == K_CH ? idx < DSFL_CHANNELS : idx <= DSFL_MIX_INSERTS); }

int auto_read(const Project *p, int param, int idx)
{
    const AutoDef *d = def_of(param);
    if (!d || idx < 0 || !idx_ok(d->kind, idx)) return 0;
    const Channel *c = &p->ch[d->kind == K_CH ? idx : 0];
    const MixTrack *m = &p->mix[d->kind == K_MIX ? idx : 0];
    int sid = auto_syrum_id(param);
    if (sid >= 0) return (int8_t)p->syrum[SYR_P_OFF + (size_t)sid];
    if (param >= P_SYN0 && param < P_SYN0 + SP_COUNT) return c->prm[param - P_SYN0];
    switch (param) {
    case P_SWING: return p->swing;
    case P_DLY_FB: return p->delayFb;
    case P_REV_SIZE: return p->revSize;
    case P_REV_DAMP: return p->revDamp;
    case P_CH_VOL: return c->vol;
    case P_CH_PAN: return c->pan;
    case P_CH_PITCH: return c->pitch;
    case P_CH_FINE: return c->fine;
    case P_CH_DRIVE: return c->drive;
    case P_MIX_VOL: return m->vol;
    case P_MIX_PAN: return m->pan;
    case P_MIX_SEND: return m->send;
    case P_MIX_REV: return m->rev;
    case P_EQ_LO:
    case P_EQ_MID:
    case P_EQ_HI: return m->eq[param - P_EQ_LO];
    default: return 0;
    }
}

void auto_write(Project *p, int param, int idx, int v)
{
    const AutoDef *d = def_of(param);
    if (!d || idx < 0 || !idx_ok(d->kind, idx)) return;
    if (v < d->lo) v = d->lo;
    if (v > d->hi) v = d->hi;
    Channel *c = &p->ch[d->kind == K_CH ? idx : 0];
    MixTrack *m = &p->mix[d->kind == K_MIX ? idx : 0];
    int sid = auto_syrum_id(param);
    if (sid >= 0) {
        p->syrum[SYR_P_OFF + (size_t)sid] = (uint8_t)(int8_t)v;
        return;
    }
    if (param >= P_SYN0 && param < P_SYN0 + SP_COUNT) {
        c->prm[param - P_SYN0] = (uint8_t)v;
        return;
    }
    switch (param) {
    case P_SWING: p->swing = (uint8_t)v; break;
    case P_DLY_FB: p->delayFb = (uint8_t)v; break;
    case P_REV_SIZE: p->revSize = (uint8_t)v; break;
    case P_REV_DAMP: p->revDamp = (uint8_t)v; break;
    case P_CH_VOL: c->vol = (uint8_t)v; break;
    case P_CH_PAN: c->pan = (int8_t)v; break;
    case P_CH_PITCH: c->pitch = (int8_t)v; break;
    case P_CH_FINE: c->fine = (int8_t)v; break;
    case P_CH_DRIVE: c->drive = (uint8_t)v; break;
    case P_MIX_VOL: m->vol = (uint8_t)v; break;
    case P_MIX_PAN: m->pan = (int8_t)v; break;
    case P_MIX_SEND: m->send = (uint8_t)v; break;
    case P_MIX_REV: m->rev = (uint8_t)v; break;
    case P_EQ_LO:
    case P_EQ_MID:
    case P_EQ_HI: m->eq[param - P_EQ_LO] = (int8_t)v; break;
    default: break;
    }
}

int auto_find(const Project *p, int param, int idx)
{
    if (auto_per_channel(param) == K_GLOBAL) idx = 0;
    for (int i = 0; i < DSFL_AUTO_LANES; i++)
        if (p->lane[i].used && p->lane[i].param == param && p->lane[i].idx == idx) return i;
    return -1;
}

int auto_count(const Project *p)
{
    int n = 0;
    for (int i = 0; i < DSFL_AUTO_LANES; i++) n += p->lane[i].used != 0;
    return n;
}

int auto_add(Project *p, int param, int idx)
{
    const AutoDef *d = def_of(param);
    if (!d || idx < 0 || !idx_ok(d->kind, idx)) return -1;
    if (d->kind == K_GLOBAL) idx = 0;
    int have = auto_find(p, param, idx);
    if (have >= 0) return have;
    for (int i = 0; i < DSFL_AUTO_LANES; i++) {
        AutoLane *l = &p->lane[i];
        if (l->used) continue;
        memset(l, 0, sizeof(*l));
        l->used = 1;
        l->param = (uint8_t)param;
        l->idx = (uint8_t)idx;
        return i;
    }
    return -1;
}

void auto_remove(Project *p, int lane)
{
    if (lane < 0 || lane >= DSFL_AUTO_LANES) return;
    for (int i = lane; i + 1 < DSFL_AUTO_LANES; i++) p->lane[i] = p->lane[i + 1];
    memset(&p->lane[DSFL_AUTO_LANES - 1], 0, sizeof(AutoLane));
}

void auto_channel_inserted(Project *p, int ch)
{
    for (int i = 0; i < DSFL_AUTO_LANES; i++) {
        AutoLane *l = &p->lane[i];
        if (l->used && auto_per_channel(l->param) == K_CH && l->idx >= ch && l->idx + 1 < DSFL_CHANNELS) l->idx++;
    }
}

void auto_channel_deleted(Project *p, int ch)
{
    for (int i = DSFL_AUTO_LANES - 1; i >= 0; i--) {
        AutoLane *l = &p->lane[i];
        if (!l->used || auto_per_channel(l->param) != K_CH) continue;
        if (l->idx == ch) auto_remove(p, i);
        else if (l->idx > ch) l->idx--;
    }
}

static int lerp(const AutoPt *a, const AutoPt *b, uint32_t t)
{
    int32_t span = (int32_t)b->t - (int32_t)a->t;
    if (span <= 0) return b->v;
    int32_t num = (int32_t)(b->v - a->v) * (int32_t)(t - a->t);
    int32_t q = num >= 0 ? (num + span / 2) / span : -((-num + span / 2) / span);
    return a->v + q;
}

int auto_value_at(const AutoLane *l, uint32_t t, int *out)
{
    int n = l->n;
    if (!l->used || n <= 0) return 0;
    if (n > DSFL_AUTO_POINTS) n = DSFL_AUTO_POINTS;
    if (t <= l->pt[0].t) {
        *out = l->pt[0].v;
        return 1;
    }
    if (t >= l->pt[n - 1].t) {
        *out = l->pt[n - 1].v;
        return 1;
    }
    int lo = 0, hi = n - 1;
    while (hi - lo > 1) {
        int mid = (lo + hi) / 2;
        if (l->pt[mid].t <= t) lo = mid;
        else hi = mid;
    }
    *out = lerp(&l->pt[lo], &l->pt[hi], t);
    return 1;
}

int auto_point_near(const AutoLane *l, uint32_t t0, uint32_t t1)
{
    int best = -1;
    uint32_t mid = (t0 + t1) / 2, bd = 0xFFFFFFFFu;
    for (int i = 0; i < l->n; i++) {
        if (l->pt[i].t < t0 || l->pt[i].t > t1) continue;
        uint32_t d = l->pt[i].t > mid ? l->pt[i].t - mid : mid - l->pt[i].t;
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

static int clampv(const AutoLane *l, int v)
{
    int lo, hi;
    if (!auto_range(l->param, &lo, &hi)) return v;
    return v < lo ? lo : v > hi ? hi : v;
}

static int insert_at(AutoLane *l, uint32_t t, int v)
{
    if (t > 0xFFFF) t = 0xFFFF;
    int k = 0;
    while (k < l->n && l->pt[k].t < t) k++;
    if (k < l->n && l->pt[k].t == t) {
        l->pt[k].v = (int16_t)v;
        return k;
    }
    if (l->n >= DSFL_AUTO_POINTS) return -1;
    memmove(&l->pt[k + 1], &l->pt[k], sizeof(AutoPt) * (size_t)(l->n - k));
    l->pt[k].t = (uint16_t)t;
    l->pt[k].v = (int16_t)v;
    l->n++;
    return k;
}

int auto_point_put(AutoLane *l, uint32_t t, int v)
{
    v = clampv(l, v);
    if (l->n >= DSFL_AUTO_POINTS) {
        int k = 0;
        while (k < l->n && l->pt[k].t != t) k++;
        if (k == l->n) auto_thin(l, DSFL_AUTO_POINTS - 8);
    }
    return insert_at(l, t, v);
}

void auto_clear_between(AutoLane *l, uint32_t a, uint32_t b)
{
    uint32_t lo = a < b ? a : b, hi = a < b ? b : a;
    int w = 0;
    for (int i = 0; i < l->n; i++)
        if (!(l->pt[i].t > lo && l->pt[i].t < hi)) l->pt[w++] = l->pt[i];
    l->n = (uint8_t)w;
}

void auto_point_del(AutoLane *l, int k)
{
    if (k < 0 || k >= l->n) return;
    memmove(&l->pt[k], &l->pt[k + 1], sizeof(AutoPt) * (size_t)(l->n - k - 1));
    l->n--;
}

int auto_point_move(AutoLane *l, int k, uint32_t t, int v)
{
    if (k < 0 || k >= l->n) return k;
    uint32_t lo = k > 0 ? l->pt[k - 1].t + 1u : 0u, hi = k + 1 < l->n ? l->pt[k + 1].t - 1u : 0xFFFFu;
    if (t < lo) t = lo;
    if (t > hi) t = hi;
    l->pt[k].t = (uint16_t)t;
    l->pt[k].v = (int16_t)clampv(l, v);
    return k;
}

void auto_record(AutoLane *l, uint32_t from, uint32_t t, int v)
{
    v = clampv(l, v);
    if (t > 0xFFFF) t = 0xFFFF;
    int w = 0;
    for (int i = 0; i < l->n; i++) {
        uint32_t pt = l->pt[i].t;
        int kill = from <= t ? (pt > from && pt <= t) : pt <= t;
        if (!kill) l->pt[w++] = l->pt[i];
    }
    l->n = (uint8_t)w;
    int k = 0;
    while (k < l->n && l->pt[k].t < t) k++;
    if (k >= 2 && l->pt[k - 1].v == v && l->pt[k - 2].v == v && l->pt[k - 1].t >= from) {
        l->pt[k - 1].t = (uint16_t)t;
        return;
    }
    if (l->n >= DSFL_AUTO_POINTS) auto_thin(l, DSFL_AUTO_POINTS - 8);
    insert_at(l, t, v);
}

void auto_thin(AutoLane *l, int target)
{
    if (target < 2) target = 2;
    while (l->n > target) {
        int best = 1;
        int32_t be = 0x7FFFFFFF;
        for (int i = 1; i + 1 < l->n; i++) {
            int32_t e = lerp(&l->pt[i - 1], &l->pt[i + 1], l->pt[i].t) - l->pt[i].v;
            if (e < 0) e = -e;
            if (e < be) {
                be = e;
                best = i;
            }
        }
        auto_point_del(l, best);
    }
}

void auto_simplify(AutoLane *l, uint32_t t0, uint32_t t1, int tol)
{
    for (;;) {
        int best = -1;
        int32_t be = tol;
        for (int i = 1; i + 1 < l->n; i++) {
            if (l->pt[i].t < t0 || l->pt[i].t > t1) continue;
            int32_t e = lerp(&l->pt[i - 1], &l->pt[i + 1], l->pt[i].t) - l->pt[i].v;
            if (e < 0) e = -e;
            if (e <= be) {
                be = e;
                best = i;
            }
        }
        if (best < 0) return;
        auto_point_del(l, best);
    }
}

uint32_t auto_span(const Project *p)
{
    uint32_t end = 0;
    for (int i = 0; i < DSFL_AUTO_LANES; i++)
        if (p->lane[i].used && p->lane[i].n && p->lane[i].pt[p->lane[i].n - 1].t > end) end = p->lane[i].pt[p->lane[i].n - 1].t;
    return end;
}

uint32_t auto_apply(Project *p, uint32_t pos)
{
    uint32_t flags = 0;
    uint8_t hold = g_autoHold;
    for (int i = 0; i < DSFL_AUTO_LANES; i++) {
        const AutoLane *l = &p->lane[i];
        if (!l->used || !l->n || ((hold >> i) & 1)) continue;
        int v;
        if (!auto_value_at(l, pos, &v)) continue;
        if (auto_read(p, l->param, l->idx) == v) continue;
        auto_write(p, l->param, l->idx, v);
        g_autoMoved = 1;
        if (l->param == P_CH_VOL || l->param == P_CH_PAN) flags |= AUTO_CH_GAIN;
        int sid = auto_syrum_id(l->param);
        if (sid >= 0) {
            flags |= AUTO_SYRUM;
            if (g_autoSyrum) g_autoSyrum(sid, v);
        }
    }
    return flags;
}

void auto_sync_targets(Project *dst, const Project *src)
{
    for (int k = 0; k < 2; k++) {
        const Project *lp = k ? dst : src;
        for (int i = 0; i < DSFL_AUTO_LANES; i++) {
            const AutoLane *l = &lp->lane[i];
            if (l->used) auto_write(dst, l->param, l->idx, auto_read(src, l->param, l->idx));
        }
    }
}
