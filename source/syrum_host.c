#include <nds.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "automation.h"
#include "history.h"
#include "mixer.h"
#include "skin.h"
#include "storage.h"
#include "syrum/presets.h"
#include "syrum/synth.h"
#include "syrum/ui.h"
#include "syrum_host.h"
#include "ui.h"
#include "views.h"

_Static_assert(sizeof(SyrPatch) <= DSFL_SYR_BYTES, "Syrum patch does not fit the project");

#define USER_MAGIC 0x31435657u

static int s_ready, s_edit, s_skin, s_cpu;
static App *s_app;
static uint32_t s_rate, s_tail;

void syrum_lock(void) { app_lock(); }
void syrum_unlock(void) { app_unlock(); }

static void ext_on(int key, int vel) { syrum_note_on(key, vel); }
static void ext_off(int key) { syrum_note_off(key); }
static void ext_all_off(void) { syrum_all_off(); }
static int ext_busy(void) { return s_tail > 0 || syrum_voices() > 0; }

static void ext_render(int16_t *lr, uint32_t n)
{
    syrum_render(lr, (int)n);
    if (syrum_voices()) s_tail = s_rate * 4;
    else s_tail = s_tail > n ? s_tail - n : 0;
}

static void ext_reset(void)
{
    syrum_kill();
    syrum_clear_fx();
    s_tail = 0;
}

static void auto_syr(int id, int v)
{
    SyrPatch *live = syrum_patch();
    if (!s_ready || id < 0 || id >= NP || live->p[id] == (int8_t)v) return;
    live->p[id] = (int8_t)v;
    syrum_changed(id);
}

static const MixExt k_ext = { ext_on, ext_off, ext_all_off, ext_render, ext_busy, ext_reset };

static void user_path(char *out, int len, const char *file)
{
    snprintf(out, len, "%s/syrum%s%s", storage_root(), file ? "/" : "", file ? file : "");
}

int syrum_host_load_user(SyrPatch *slots, int n)
{
    if (!storage_ok()) return 0;
    char path[DSFL_PATH_MAX];
    user_path(path, sizeof(path), "presets.bin");
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint32_t magic = 0, size = 0;
    int ok = fread(&magic, 4, 1, f) == 1 && fread(&size, 4, 1, f) == 1 && magic == USER_MAGIC && size == sizeof(SyrPatch);
    if (ok) ok = fread(slots, sizeof(SyrPatch), (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

int syrum_host_save_user(const SyrPatch *slots, int n)
{
    if (!storage_ok()) return 0;
    char dir[DSFL_PATH_MAX], path[DSFL_PATH_MAX], tmp[DSFL_PATH_MAX + 4];
    user_path(dir, sizeof(dir), NULL);
    user_path(path, sizeof(path), "presets.bin");
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    mkdir(dir, 0777);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    uint32_t magic = USER_MAGIC, size = sizeof(SyrPatch);
    int ok = fwrite(&magic, 4, 1, f) == 1 && fwrite(&size, 4, 1, f) == 1 && fwrite(slots, sizeof(SyrPatch), (size_t)n, f) == (size_t)n;
    ok = fclose(f) == 0 && ok;
    if (!ok) return 0;
    remove(path);
    return rename(tmp, path) == 0;
}

int syrum_host_cpu(void) { return s_cpu; }
int syrum_host_drops(void) { return 0; }

void syrum_host_swap(int on)
{
    if (on) lcdMainOnTop();
    else lcdMainOnBottom();
}

int syrum_host_ready(void) { return s_ready; }

int syrum_host_wave(int16_t *out, int n)
{
    if (!s_ready) return 0;
    syrum_morph_view(0, out, n);
    return 1;
}

int syrum_host_start(uint32_t rate)
{
    if (s_ready) return 1;
    if (!syrum_init((int)rate, isDSiMode())) return 0;
    syrum_ui_init();
    s_rate = rate;
    s_ready = 1;
    g_autoSyrum = auto_syr;
    return 1;
}

void syrum_host_set_rate(uint32_t rate)
{
    if (!s_ready || rate == s_rate) return;
    SyrPatch keep = *syrum_patch();
    syrum_init((int)rate, isDSiMode());
    syrum_load(&keep);
    s_rate = rate;
}

void syrum_host_attach(const void *mixer)
{
    g_mixExt = &k_ext;
    g_mixExtOwner = mixer;
}

void syrum_host_default_patch(Project *p)
{
    SyrPatch d;
    syrum_preset_get(0, &d);
    memset(p->syrum, 0, sizeof(p->syrum));
    memcpy(p->syrum, &d, sizeof(d));
}

void syrum_host_cpu_load(int pct)
{
    s_cpu = pct;
    if (s_ready) syrum_cpu_feedback(pct);
}

void syrum_host_overload(void)
{
    if (s_ready && syrum_voices()) syrum_overload();
}

void syrum_host_sync(Project *p)
{
    if (!s_ready || s_edit || mixer_ext_channel(p) < 0) return;
    SyrPatch *live = syrum_patch();
    if (!((const SyrPatch *)p->syrum)->name[0]) syrum_host_default_patch(p);
    if (memcmp(live, p->syrum, sizeof(SyrPatch))) syrum_load((const SyrPatch *)p->syrum);
}

int syrum_edit_active(void) { return s_edit; }

void syrum_host_edited(int id)
{
    int prm = auto_syrum_param(id);
    if (!s_app || prm < 0) return;
    app_lock();
    ((SyrPatch *)s_app->proj.syrum)->p[id] = syrum_patch()->p[id];
    app_unlock();
    autorec_value(s_app, prm);
    if (s_app->autoRec && s_app->tr.playing) {
        char t[24];
        snprintf(t, sizeof(t), "REC %s", auto_param_name(prm));
        syrum_ui_toast(t);
    }
}

void syrum_edit_open(App *a)
{
    if (!s_ready) return;
    syrum_host_sync(&a->proj);
    history_checkpoint(a);
    s_skin = skin_get();
    skin_set(SKIN_CLASSIC);
    s_app = a;
    s_edit = 1;
    syrum_ui_open();
    syrum_ui_toast("Y: back to DS-FL");
    for (int k = 0; k < 2; k++) g_syrDirty[k].n = 0;
    ui_rows(&g_top, 0, GH);
    ui_rows(&g_bot, 0, GH);
    ui_present(1, 1);
}

void syrum_edit_close(App *a)
{
    if (!s_edit) return;
    syrum_ui_close();
    memcpy(a->proj.syrum, syrum_patch(), sizeof(SyrPatch));
    history_commit(a, 0);
    s_edit = 0;
    lcdMainOnBottom();
    skin_set(s_skin);
    a->plugOpen = 0;
    a->tweak = 0;
    ui_mark_all(a);
}

static int keys_of(int k)
{
    static const struct {
        int ds, syr;
    } map[] = { { KEY_A, K_A }, { KEY_B, K_B }, { KEY_X, K_X }, { KEY_SELECT, K_SELECT }, { KEY_LEFT, K_LEFT }, { KEY_RIGHT, K_RIGHT },
        { KEY_UP, K_UP }, { KEY_DOWN, K_DOWN }, { KEY_L, K_L }, { KEY_R, K_R } };
    int o = 0;
    for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (k & map[i].ds) o |= map[i].syr;
    return o;
}

void syrum_edit_frame(App *a, const Input *in)
{
    SyrInput si = { keys_of(in->down), keys_of(in->held) | ((in->held & KEY_START) ? K_START : 0), in->touching, in->tx, in->ty };
    syrum_ui_frame(&si);
    memcpy(a->proj.syrum, syrum_patch(), sizeof(SyrPatch));
    for (int k = 0; k < 2; k++) {
        SyrBands *b = &g_syrDirty[k];
        for (int i = 0; i < b->n; i++) ui_rows(k ? &g_bot : &g_top, b->y0[i], b->y1[i]);
        b->n = 0;
    }
    ui_present(1, 1);
}
