#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "automation.h"
#include "engine.h"
#include "mixer.h"
#include "param_ids.h"
#include "project.h"

static int g_fail;
#define CHECK(c)                                                                                                                           \
    do {                                                                                                                                   \
        if (!(c)) {                                                                                                                        \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);                                                                            \
            g_fail++;                                                                                                                      \
        }                                                                                                                                  \
    } while (0)

static Project P, Q;
static Mixer M;
static uint8_t buf[PROJECT_MAX_SIZE];

static void lanes(void)
{
    printf("lanes\n");
    engine_default_project(&P);
    CHECK(auto_count(&P) == 0);
    int got[DSFL_AUTO_LANES + 1];
    for (int i = 0; i < DSFL_AUTO_LANES + 1; i++) got[i] = auto_add(&P, P_CH_VOL, i);
    for (int i = 0; i < DSFL_AUTO_LANES; i++) CHECK(got[i] == i);
    CHECK(got[DSFL_AUTO_LANES] == -1);
    CHECK(auto_add(&P, P_CH_VOL, 3) == 3);
    CHECK(auto_add(&P, P_PRESET, 0) == -1);
    CHECK(auto_add(&P, P_BPM, 0) == -1);
    auto_remove(&P, 2);
    CHECK(auto_count(&P) == DSFL_AUTO_LANES - 1 && P.lane[2].idx == 3);
    printf("  8 lanes fit, the 9th is refused, removing one frees a slot\n");

    engine_default_project(&P);
    int l0 = auto_add(&P, P_CH_VOL, 1), l1 = auto_add(&P, P_CH_PAN, 3), l2 = auto_add(&P, P_MIX_VOL, 3);
    CHECK(l0 == 0 && l1 == 1 && l2 == 2);
    engine_channel_delete(&P, 1);
    CHECK(auto_count(&P) == 2 && P.lane[0].param == P_CH_PAN && P.lane[0].idx == 2 && P.lane[1].param == P_MIX_VOL && P.lane[1].idx == 3);
    printf("  deleting a channel drops its lanes and shifts the others\n");
    int dl = auto_add(&P, P_CH_FINE, 3);
    engine_channel_dup(&P, 1);
    CHECK(P.lane[0].idx == 3 && P.lane[dl].idx == 4);
    auto_remove(&P, dl);
    printf("  duplicating a channel keeps lanes on the right channels\n");
    CHECK(auto_find(&P, P_SWING, 5) < 0);
    int sw = auto_add(&P, P_SWING, 9);
    CHECK(sw >= 0 && P.lane[sw].idx == 0 && auto_find(&P, P_SWING, 4) == sw);
}

static void points(void)
{
    printf("points\n");
    AutoLane l;
    memset(&l, 0, sizeof(l));
    l.used = 1;
    l.param = P_CH_VOL;
    l.used = 1;
    int v = -1;
    CHECK(!auto_value_at(&l, 10, &v));
    auto_point_put(&l, 100, 0);
    auto_point_put(&l, 300, 100);
    auto_point_put(&l, 200, 127);
    CHECK(l.n == 3 && l.pt[0].t == 100 && l.pt[1].t == 200 && l.pt[2].t == 300);
    auto_value_at(&l, 0, &v);
    CHECK(v == 0);
    auto_value_at(&l, 150, &v);
    CHECK(v == 64);
    auto_value_at(&l, 250, &v);
    CHECK(v == 113 || v == 114);
    auto_value_at(&l, 5000, &v);
    CHECK(v == 100);
    auto_point_put(&l, 200, 500);
    CHECK(l.n == 3 && l.pt[1].v == 127);
    printf("  linear in between, held before the first and after the last point\n");
    auto_point_move(&l, 1, 50, 10);
    CHECK(l.pt[1].t == 101 && l.pt[1].v == 10);
    auto_point_move(&l, 1, 900, 10);
    CHECK(l.pt[1].t == 299);
    auto_point_del(&l, 1);
    CHECK(l.n == 2 && l.pt[1].t == 300);
    printf("  moved points stay between their neighbours\n");

    memset(&l, 0, sizeof(l));
    l.used = 1;
    l.param = P_CH_VOL;
    l.used = 1;
    for (uint32_t t = 0; t < 2000; t += 10) auto_point_put(&l, t, (int)(t * 127 / 2000));
    CHECK(l.n <= DSFL_AUTO_POINTS);
    auto_value_at(&l, 1000, &v);
    CHECK(abs(v - 63) <= 2);
    printf("  a full lane thins itself (%d points) and keeps its shape\n", l.n);

    memset(&l, 0, sizeof(l));
    l.used = 1;
    l.param = P_CH_VOL;
    l.used = 1;
    for (uint32_t t = 0; t <= 960; t += 24) auto_point_put(&l, t, 20);
    uint32_t from = 200;
    for (uint32_t t = 210; t <= 600; t += 6) {
        auto_record(&l, from, t, 90);
        from = t;
    }
    auto_value_at(&l, 400, &v);
    CHECK(v == 90);
    auto_value_at(&l, 900, &v);
    CHECK(v == 20);
    int inside = 0;
    for (int i = 0; i < l.n; i++) inside += l.pt[i].t > 210 && l.pt[i].t < 600;
    CHECK(inside == 0);
    printf("  recording over a lane replaces what was there; holding still adds 2 points, not 60\n");
    auto_record(&l, 950, 40, 5);
    auto_value_at(&l, 40, &v);
    CHECK(v == 5);
}

static void apply(void)
{
    printf("apply\n");
    engine_default_project(&P);
    int k = auto_add(&P, P_CH_VOL, 0);
    auto_point_put(&P.lane[k], 0, 0);
    auto_point_put(&P.lane[k], 384, 127);
    int s = auto_add(&P, P_SWING, 0);
    auto_point_put(&P.lane[s], 0, 80);
    int f = auto_add(&P, P_SYN0 + SP_CUT, 2);
    auto_point_put(&P.lane[f], 0, 30);
    int y = auto_add(&P, P_SYR_CUT, 4);
    auto_point_put(&P.lane[y], 0, 77);
    uint32_t fl = auto_apply(&P, 192);
    CHECK(P.ch[0].vol == 64 && P.swing == DSFL_SWING_MAX && P.ch[2].prm[SP_CUT] == 30 && auto_read(&P, P_SYR_CUT, 4) == 77);
    CHECK((fl & AUTO_CH_GAIN) && (fl & AUTO_SYRUM));
    g_autoHold = (uint8_t)(1u << k);
    P.ch[0].vol = 3;
    auto_apply(&P, 300);
    CHECK(P.ch[0].vol == 3);
    g_autoHold = 0;
    printf("  values land on the targets; a lane being recorded is left alone\n");

    Q = P;
    Q.ch[0].vol = 120;
    Q.swing = 5;
    Q.ch[3].vol = 9;
    auto_sync_targets(&Q, &P);
    CHECK(Q.ch[0].vol == P.ch[0].vol && Q.swing == P.swing && Q.ch[3].vol == 9);
    printf("  undo ignores values that only moved because of automation\n");
}

static void save(void)
{
    printf("save\n");
    engine_default_project(&P);
    P.swing = 61;
    P.ch[2].flags |= CH_FLAG_NOSWING;
    int k = auto_add(&P, P_MIX_SEND, 2);
    auto_point_put(&P.lane[k], 0, 10);
    auto_point_put(&P.lane[k], 1536, 120);
    int j = auto_add(&P, P_CH_PAN, 1);
    auto_point_put(&P.lane[j], 96, -64);
    uint32_t n = project_serialize(&P, buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(project_deserialize(&Q, buf, n) == PRJ_OK);
    CHECK(Q.swing == 61 && (Q.ch[2].flags & CH_FLAG_NOSWING));
    CHECK(!memcmp(Q.lane, P.lane, sizeof(P.lane)));
    printf("  lanes, swing and the ignore-swing flag survive a save\n");

    buf[4] = 3;
    uint32_t crc = project_crc32(buf, n - 4);
    for (int i = 0; i < 4; i++) buf[n - 4 + i] = (uint8_t)(crc >> (8 * i));
    CHECK(project_deserialize(&Q, buf, n) == PRJ_OK && Q.swing == 31);
    printf("  a version 3 file still opens, with its swing converted\n");

    buf[4] = 9;
    crc = project_crc32(buf, n - 4);
    for (int i = 0; i < 4; i++) buf[n - 4 + i] = (uint8_t)(crc >> (8 * i));
    CHECK(project_deserialize(&Q, buf, n) == PRJ_ERR_VERSION);
}

static int16_t k_tone[48000];

static double rms(const int16_t *d, int n)
{
    double s = 0;
    for (int i = 0; i < n; i++) s += (double)d[2 * i] * d[2 * i];
    return sqrt(s / n);
}

static void render(void)
{
    printf("render\n");
    for (int i = 0; i < 48000; i++) k_tone[i] = (int16_t)(12000 * sin(i * 0.05));
    engine_default_project(&P);
    P.noteCount = 0;
    P.curPat = 1;
    P.pat[1].lenSteps = 64;
    for (int c = 0; c < DSFL_CHANNELS; c++) P.ch[c].mixTrack = 0;
    P.pat[1].steps[0][0].on = 1;
    P.ch[0].vol = 127;
    memset(P.clips, 0, sizeof(P.clips));
    engine_clip_add(&P, 0, 0, 1);
    P.songMode = 1;
    engine_rebuild_cache(&P);
    int k = auto_add(&P, P_CH_VOL, 0);
    auto_point_put(&P.lane[k], 0, 127);
    auto_point_put(&P.lane[k], 384, 0);
    mixer_init(&M, 32768);
    M.masterQ8 = 256;
    mixer_set_clipper(&M, 100, 100);
    mixer_set_sample(&M, 0, k_tone, 48000, 32768);
    Transport t;
    transport_start(&t);
    mixer_start_transport(&M);
    static int16_t out[2 * 8192];
    uint32_t bar = (uint32_t)(32768.0 * 60 / 140 * 4);
    mixer_render(&M, &P, &t, out, 2048);
    double a = rms(out + 1024, 512);
    uint32_t done = 2048;
    while (done < bar / 2) {
        uint32_t n = bar / 2 - done > 8192 ? 8192 : bar / 2 - done;
        mixer_render(&M, &P, &t, out, n);
        done += n;
    }
    mixer_render(&M, &P, &t, out, 2048);
    double b = rms(out + 1024, 512);
    printf("  a held note fades with its volume lane: %.0f at the start, %.0f half way\n", a, b);
    CHECK(b < a * 0.7 && b > a * 0.15);
    P.songMode = 0;
    P.ch[0].vol = 127;
    transport_start(&t);
    mixer_start_transport(&M);
    mixer_render(&M, &P, &t, out, 8192);
    mixer_render(&M, &P, &t, out, 4096);
    CHECK(P.ch[0].vol == 127);
    printf("  in PAT mode the lanes leave the knobs alone\n");
    mixer_free(&M);
}

static void simplify(void)
{
    AutoLane l;
    memset(&l, 0, sizeof(l));
    l.param = P_CH_VOL;
    l.used = 1;
    for (uint32_t k = 0; k < 90; k++) auto_point_put(&l, k * 10, k < 45 ? (int)k * 2 : 180 - (int)k * 2);
    int before = l.n;
    auto_simplify(&l, 0, 0xFFFF, 2);
    printf("  a recorded up-and-down sweep: %d points -> %d\n", before, l.n);
    CHECK(l.n <= 5);
    int v;
    auto_value_at(&l, 440, &v);
    CHECK(v >= 84 && v <= 92);
    memset(&l, 0, sizeof(l));
    l.param = P_CH_VOL;
    l.used = 1;
    for (uint32_t k = 0; k < 40; k++) auto_point_put(&l, k * 10, 50);
    auto_point_put(&l, 1000, 100);
    auto_simplify(&l, 0, 200, 2);
    CHECK(l.pt[l.n - 1].t == 1000 && l.pt[l.n - 1].v == 100);
    CHECK(l.n < 25);
    printf("  points outside the stroke are left alone\n");
}

static void syrum_targets(void)
{
    auto_init();
    int ok = 0;
    for (int id = 0; id < NP; id++)
        if (auto_syrum_param(id) >= 0) ok++;
    printf("  %d of %d Syrum parameters can be automated\n", ok, NP);
    CHECK(ok > 40);
    CHECK(auto_syrum_param(P_F_CUT) == P_SYR_CUT);
    CHECK(auto_syrum_param(P_A_WT) == P_SYR_WT);
    CHECK(auto_syrum_param(P_A_ON) < 0 && auto_syrum_param(P_F_TYPE) < 0 && auto_syrum_param(P_A_TBL) < 0 && auto_syrum_param(P_POLY) < 0);
    int dr = auto_syrum_param(P_D_DRIVE), am = auto_syrum_param(P_E2_AMT);
    CHECK(auto_syrum_id(dr) == P_D_DRIVE);
    int lo, hi;
    auto_range(am, &lo, &hi);
    CHECK(lo == -64 && hi == 63);
    printf("  lane names: %s, %s, %s\n", auto_param_name(dr), auto_param_name(am), auto_param_name(auto_syrum_param(P_L1_RATE)));
    CHECK(strcmp(auto_param_name(auto_syrum_param(P_A_LVL)), auto_param_name(auto_syrum_param(P_B_LVL))) != 0);
    static Project p;
    engine_default_project(&p);
    auto_write(&p, am, 0, -40);
    CHECK(auto_read(&p, am, 0) == -40);
    auto_write(&p, am, 0, 200);
    CHECK(auto_read(&p, am, 0) == 63);
}

int main(void)
{
    syrum_targets();
    simplify();
    lanes();
    points();
    apply();
    save();
    render();
    if (g_fail) printf("\n%d FAILURES\n", g_fail);
    else printf("\nALL AUTOMATION TESTS PASSED\n");
    return g_fail ? 1 : 0;
}
