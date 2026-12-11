#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "audio_ds.h"
#include "export.h"
#include "midi.h"
#include "storage.h"
#include "ui.h"
#include "views.h"

#define EX_X 16
#define EX_W 224
#define EX_Y 20
#define OPT_Y 56
#define OPT_H 26
#define MODE_Y 36

static char s_what[48];
static int s_step, s_steps, s_cancel, s_song;

static void safe_name(const char *src, char *out, int n)
{
    int j = 0;
    for (int i = 0; src[i] && j < n - 1; i++) {
        char c = src[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_';
        out[j++] = ok ? c : '_';
    }
    while (j && out[j - 1] == ' ') j--;
    out[j] = 0;
    if (!j) snprintf(out, (size_t)n, "My beat");
}

static int exists(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0;
}

static void unique(char *out, int n, const char *dir, const char *base, const char *ext)
{
    snprintf(out, (size_t)n, "%s/%s%s", dir, base, ext);
    for (int k = 2; k < 1000 && exists(out); k++) snprintf(out, (size_t)n, "%s/%s_%d%s", dir, base, k, ext);
}

static int project_dir(App *a, char *dir, int n, char *nm, int nn)
{
    safe_name(a->proj.name[0] ? a->proj.name : "My beat", nm, nn);
    snprintf(dir, (size_t)n, "%s/exports", storage_root());
    mkdir(dir, 0777);
    snprintf(dir, (size_t)n, "%s/exports/%s", storage_root(), nm);
    mkdir(dir, 0777);
    return exists(dir);
}

static uint64_t free_bytes(void)
{
    struct statvfs st;
    if (statvfs(storage_root(), &st) != 0) return (uint64_t)-1;
    return (uint64_t)st.f_bavail * (uint64_t)(st.f_frsize ? st.f_frsize : st.f_bsize);
}

static int song_ok(App *a) { return engine_song_bars(&a->proj) > 0; }

void export_open(App *a)
{
    if (!storage_ok()) {
        app_status(a, "No SD card - can't export");
        return;
    }
    if (a->tr.playing) audio_stop();
    if (!a->proj.name[0]) snprintf(a->proj.name, sizeof(a->proj.name), "Beat %d", (act_song_count() + 1) % 1000);
    a->expOpen = 1;
    a->fileOpen = 0;
    a->dd = 0;
    s_song = a->proj.songMode && song_ok(a);
    ui_mark_all(a);
}

static void icon(Surf *s, int kind, int x, int y, Col c)
{
    if (kind == 0) {
        for (int i = 0; i < 9; i++) {
            int h = 2 + ((i * 7) % 5) * 2;
            gfx_vline(s, x + 1 + i * 2, y + 8 - h / 2, h, c);
        }
    } else if (kind == 1) {
        for (int i = 0; i < 3; i++) {
            gfx_hline(s, x, y + 2 + i * 5, 18, c);
            gfx_fill(s, x + 2 + i * 5, y + i * 5, 3, 5, c);
        }
    } else {
        gfx_rect(s, x, y, 18, 15, c);
        for (int i = 1; i < 6; i++) gfx_vline(s, x + i * 3, y, 15, c);
        for (int i = 0; i < 5; i++)
            if (i != 2) gfx_fill(s, x + 2 + i * 3, y, 2, 9, c);
    }
}

void export_draw(App *a, Surf *s)
{
    char t[48], nm[24];
    gfx_blend(s, 0, 0, GW, DOCK_Y, HEXC(0x000000), 8);
    ui_window(s, EX_X, EX_Y - 6, EX_W, 152, "Export to SD card");
    ui_close(s, EX_X + EX_W - 8, EX_Y + 1);
    int so = song_ok(a);
    ui_button(s, EX_X + 8, MODE_Y - 4, 70, 15, "Whole song", s_song);
    ui_button(s, EX_X + 82, MODE_Y - 4, 70, 15, "This pattern", !s_song);
    if (!so) gfx_blend(s, EX_X + 8, MODE_Y - 4, 70, 15, C_WIN, 9);
    static const char *lab[3] = { "Mix", "Stems", "MIDI" };
    static const char *sub[3] = { "One WAV of everything", "A WAV for each mixer track", "Notes for FL or any DAW" };
    for (int i = 0; i < 3; i++) {
        int y = OPT_Y + i * (OPT_H + 4);
        ui_button(s, EX_X + 8, y, EX_W - 16, OPT_H, NULL, 0);
        icon(s, i, EX_X + 16, y + 5, C_ACCENT);
        gfx_text(s, F_BODY, EX_X + 44, y + 1, lab[i], C_TEXT);
        gfx_text(s, F_SMALL, EX_X + 44, y + 13, sub[i], C_TEXT_DIM);
    }
    safe_name(a->proj.name[0] ? a->proj.name : "My beat", nm, sizeof(nm));
    snprintf(t, sizeof(t), "Saves to dsfl/exports/%s/", nm);
    gfx_text_fit(s, F_SMALL, EX_X + 8, OPT_Y + 3 * (OPT_H + 4) + 1, EX_W - 16, t, C_TEXT_DIM);
}

#define PG_X 28
#define PG_Y 62
#define PG_W 200
#define CAN_X (PG_X + PG_W / 2 - 30)
#define CAN_Y (PG_Y + 46)

static int s_dimmed;

static void progress(int pct)
{
    Surf *s = &g_bot;
    if (!s_dimmed) {
        gfx_fill(s, EX_X, EX_Y - 6, EX_W, 152, C_DESK);
        gfx_blend(s, 0, 0, GW, DOCK_Y, HEXC(0x000000), 6);
        ui_rows(s, 0, DOCK_Y);
        s_dimmed = 1;
    }
    ui_window(s, PG_X, PG_Y, PG_W, 70, "Exporting");
    gfx_text_fit(s, F_SMALL, PG_X + 10, PG_Y + 17, PG_W - 20, s_what, C_TEXT);
    int all = s_steps ? s_steps : 1, p = (s_step * 100 + (pct > 100 ? 100 : pct)) / all;
    gfx_fill(s, PG_X + 10, PG_Y + 31, PG_W - 20, 9, HEXC(0x161B1D));
    gfx_fill(s, PG_X + 10, PG_Y + 31, p * (PG_W - 20) / 100, 9, C_ACCENT);
    char b[8];
    snprintf(b, sizeof(b), "%d%%", p);
    gfx_text_r(s, F_SMALL, PG_X + PG_W - 10, PG_Y + 17, b, C_ACCENT);
    ui_button(s, CAN_X, CAN_Y, 60, 15, "Cancel", 0);
    ui_rows(s, PG_Y, PG_Y + 72);
    ui_present(1, 0);
}

static int exp_cb(int pct, void *u)
{
    (void)u;
    progress(pct);
#ifdef DSFL_SIM
    extern int sim_live_export;
    if (sim_live_export) swiWaitForVBlank();
#endif
    scanKeys();
    uint32_t h = keysHeld();
    if (h & KEY_B) s_cancel = 1;
    if (h & KEY_TOUCH) {
        touchPosition tp;
        touchRead(&tp);
        if (tp.px >= CAN_X && tp.px < CAN_X + 60 && tp.py >= CAN_Y - 4 && tp.py < CAN_Y + 19) s_cancel = 1;
    }
    return s_cancel;
}

static int room_for(App *a, uint64_t need)
{
    snprintf(s_what, sizeof(s_what), "Checking the free space...");
    progress(0);
    uint64_t have = free_bytes();
    if (have == (uint64_t)-1 || have >= need + 256 * 1024) return 1;
    s_dimmed = 0;
    char l1[44], l2[44];
    snprintf(l1, sizeof(l1), "This needs about %lu KB,", (unsigned long)(need / 1024 + 256));
    snprintf(l2, sizeof(l2), "the card has %lu KB free.", (unsigned long)(have / 1024));
    app_popup(a, "SD card is too full", l1, l2, "Free some space and try again.");
    return 0;
}

static int used_tracks(App *a, uint16_t *mask, int *count)
{
    uint8_t used[DSFL_CHANNELS];
    Project *p = &a->proj;
    int was = p->songMode;
    p->songMode = (uint8_t)s_song;
    int n = midi_active(p, used);
    p->songMode = (uint8_t)was;
    if (!s_song) {
        memset(used, 0, sizeof(used));
        n = 0;
        for (int c = 0; c < p->numChannels; c++)
            if (bounce_has_part(p, c, p->curPat)) {
                used[c] = 1;
                n++;
            }
    }
    *mask = 0;
    *count = 0;
    for (int c = 0; c < p->numChannels; c++)
        if (used[c] && engine_channel_audible(p, c)) {
            int k = p->ch[c].mixTrack <= DSFL_MIX_INSERTS ? p->ch[c].mixTrack : 0;
            if (!(*mask & (1u << k))) (*count)++;
            *mask |= (uint16_t)(1u << k);
        }
    return n;
}

static void finish(App *a, int ok, const char *msg)
{
    s_dimmed = 0;
    a->expOpen = 0;
    s_steps = 0;
    s_step = 0;
    if (ok) app_status(a, msg);
    ui_mark_all(a);
}

static void do_mix(App *a)
{
    char dir[DSFL_PATH_MAX], nm[24], base[40], path[DSFL_PATH_MAX + 16], err[48];
    if (!project_dir(a, dir, sizeof(dir), nm, sizeof(nm))) {
        finish(a, 0, NULL);
        app_status(a, "Can't make the exports folder");
        return;
    }
    if (!room_for(a, (uint64_t)export_frames(&a->proj, audio_rate(), s_song) * 4 + 44)) {
        a->expOpen = 0;
        return;
    }
    snprintf(base, sizeof(base), "%s%s", nm, s_song ? "" : " loop");
    unique(path, sizeof(path), dir, base, ".wav");
    snprintf(s_what, sizeof(s_what), "Mix: %s", strrchr(path, '/') + 1);
    s_step = 0;
    s_steps = 1;
    s_cancel = 0;
    int ok = audio_export_with(&a->proj, path, s_song, exp_cb, a, err, sizeof(err));
    if (!ok) {
        finish(a, 0, NULL);
        app_status(a, err);
        return;
    }
    char png[DSFL_PATH_MAX];
    share_write_card(a, path, png, sizeof(png));
    char msg[64];
    snprintf(msg, sizeof(msg), "Saved %.50s", strrchr(path, '/') + 1);
    finish(a, 1, msg);
    snprintf(a->sharePath, sizeof(a->sharePath), "%s", strrchr(path, '/') + 1);
    a->shareOpen = 1;
    a->tutExported = 1;
}

static void do_stems(App *a)
{
    Project *p = &a->proj;
    char dir[DSFL_PATH_MAX], nm[24], sdir[DSFL_PATH_MAX + 16], path[DSFL_PATH_MAX + 48], err[48];
    uint16_t mask;
    int nTracks;
    if (!used_tracks(a, &mask, &nTracks) || !nTracks) {
        finish(a, 0, NULL);
        app_status(a, "Nothing to export yet");
        return;
    }
    if (!project_dir(a, dir, sizeof(dir), nm, sizeof(nm))) {
        finish(a, 0, NULL);
        app_status(a, "Can't make the exports folder");
        return;
    }
    if (!room_for(a, ((uint64_t)export_frames(p, audio_rate(), s_song) * 4 + 44) * (uint64_t)nTracks)) {
        a->expOpen = 0;
        return;
    }
    char base[40];
    snprintf(base, sizeof(base), "%s stems", nm);
    unique(sdir, sizeof(sdir), dir, base, "");
    mkdir(sdir, 0777);
    Project *cp = (Project *)malloc(sizeof(Project));
    if (!cp) {
        finish(a, 0, NULL);
        app_status(a, "Out of memory");
        return;
    }
    s_steps = nTracks;
    s_step = 0;
    s_cancel = 0;
    int ok = 1, made = 0;
    char done[DSFL_MIX_INSERTS + 1][DSFL_PATH_MAX + 48];
    for (int k = 0; k <= DSFL_MIX_INSERTS && ok; k++) {
        if (!(mask & (1u << k))) continue;
        *cp = *p;
        for (int c = 0; c < DSFL_CHANNELS; c++) {
            int on = c < p->numChannels && (p->ch[c].mixTrack <= DSFL_MIX_INSERTS ? p->ch[c].mixTrack : 0) == k &&
                     engine_channel_audible(p, c);
            cp->ch[c].solo = (uint8_t)on;
            if (on) cp->ch[c].mute = 0;
        }
        for (int m = 0; m <= DSFL_MIX_INSERTS; m++) cp->mix[m].solo = 0;
        engine_rebuild_cache(cp);
        char tn[16];
        safe_name(k ? p->mix[k].name : "Master", tn, sizeof(tn));
        snprintf(path, sizeof(path), "%s/%02d %s.wav", sdir, k, tn);
        snprintf(s_what, sizeof(s_what), "Stem %d of %d: %s", s_step + 1, nTracks, tn);
        ok = audio_export_with(cp, path, s_song, exp_cb, a, err, sizeof(err));
        if (ok) snprintf(done[made++], sizeof(done[0]), "%s", path);
        s_step++;
    }
    free(cp);
    if (!ok) {
        for (int i = 0; i < made; i++) remove(done[i]);
        remove(sdir);
        finish(a, 0, NULL);
        app_status(a, err);
        return;
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "%d stems in exports/%.20s/", made, nm);
    finish(a, 1, msg);
}

static void do_midi(App *a)
{
    char dir[DSFL_PATH_MAX], nm[24], path[DSFL_PATH_MAX + 16];
    if (!project_dir(a, dir, sizeof(dir), nm, sizeof(nm))) {
        finish(a, 0, NULL);
        app_status(a, "Can't make the exports folder");
        return;
    }
    snprintf(s_what, sizeof(s_what), "MIDI");
    s_steps = 1;
    s_step = 0;
    progress(0);
    uint32_t len = 0;
    uint8_t *b = midi_export(&a->proj, s_song ? -1 : a->proj.curPat, &len);
    if (!b) {
        finish(a, 0, NULL);
        app_status(a, "No notes to export yet");
        return;
    }
    char base[40];
    snprintf(base, sizeof(base), "%s%s", nm, s_song ? "" : " loop");
    unique(path, sizeof(path), dir, base, ".mid");
    FILE *f = fopen(path, "wb");
    int ok = f && fwrite(b, 1, len, f) == len;
    if (f && fclose(f) != 0) ok = 0;
    free(b);
    progress(100);
    if (!ok) {
        remove(path);
        finish(a, 0, NULL);
        app_status(a, "Write failed (SD full?)");
        return;
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "Saved %.50s", strrchr(path, '/') + 1);
    finish(a, 1, msg);
}

static void run(App *a, int what)
{
    a->expOpen = 2;
    if (what == 0) do_mix(a);
    else if (what == 1) do_stems(a);
    else do_midi(a);
}

void export_input(App *a, Input *in)
{
    if (in->down & KEY_B) {
        a->expOpen = 0;
        ui_mark_all(a);
        return;
    }
    if (in->down & KEY_A) {
        run(a, 0);
        return;
    }
    if (!in->tdown) return;
    int x = in->tx, y = in->ty;
    if (y < EX_Y + 10 && x >= EX_X + EX_W - 16) {
        a->expOpen = 0;
        ui_mark_all(a);
        return;
    }
    if (y >= MODE_Y - 4 && y < MODE_Y + 11) {
        if (x >= EX_X + 8 && x < EX_X + 78 && song_ok(a)) s_song = 1;
        else if (x >= EX_X + 82 && x < EX_X + 152) s_song = 0;
        else if (x < EX_X + 78) app_status(a, "The playlist is empty: place a pattern first");
        a->dirtyBot = 1;
        return;
    }
    for (int i = 0; i < 3; i++) {
        int oy = OPT_Y + i * (OPT_H + 4);
        if (y >= oy && y < oy + OPT_H && x >= EX_X + 8 && x < EX_X + EX_W - 8) {
            run(a, i);
            return;
        }
    }
    if (x < EX_X || x >= EX_X + EX_W || y < EX_Y - 6 || y >= EX_Y + 146) {
        a->expOpen = 0;
        ui_mark_all(a);
    }
}
