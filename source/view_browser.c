#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "audio_ds.h"
#include "storage.h"

#define LIST_Y (TITLE_H + 1)
#define ROW SY(14)
#define VIS_ALL ((DOCK_Y - LIST_Y - 1) / ROW)
#define RY ((ROW - 14) / 2) // row content y offset (0 on the DS)
#define TB ((TITLE_H - 16) / 2)
#define OV_X TX(9) // top-screen preview panel
#define OV_Y (TOP_WY + 18)
#define OV_W (TW - 2 * OV_X)
#define OV_H SY(60)
#define VIS (a->brKitN ? VIS_ALL - 1 : VIS_ALL)
#define KIT_Y (LIST_Y + (VIS_ALL - 1) * ROW)

enum { D_NONE, D_SCROLL, D_ROW };

static void kit_scan(App *a)
{
    char p[DSFL_PATH_MAX + 16], line[160];
    a->brKitN = 0;
    snprintf(p, sizeof(p), "%s/kit.txt", a->br.dir);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof(line), f))
        if (line[0] != '#' && strchr(line, '|')) a->brKitN++;
    fclose(f);
}

void browser_enter(App *a)
{
    if (!storage_ok()) {
        app_status(a, "No SD card found");
        return;
    }
    char root[DSFL_PATH_MAX];
    if (!a->brKitsSet) {
        a->brKits = 1;
        a->brKitsSet = 1;
    }
    storage_path(root, sizeof(root), a->brKits ? "kits" : "samples");
    const char *start = strncmp(a->lastBrowseDir, root, strlen(root)) ? "" : a->lastBrowseDir;
    if (!browser_open(&a->br, root, start)) app_status(a, a->brKits ? "No kits yet: put kits in dsfl/kits" : "Can't read /dsfl/samples");
    a->brScroll = 0;
    kit_scan(a);
}

static void icon_folder(Surf *s, int x, int y, int open)
{
    gfx_fill(s, x, y + 1, 5, 2, HEXC(0xC9A65A));
    gfx_round(s, x, y + 3, 11, 7, open ? HEXC(0xE0BE6C) : HEXC(0xC9A65A));
}

static void icon_wave(Surf *s, int x, int y)
{
    static const int h[6] = { 2, 5, 8, 4, 6, 3 };
    for (int i = 0; i < 6; i++) gfx_vline(s, x + i * 2, y + 6 - h[i] / 2, h[i], HEXC(0x7FB7D6));
}

void browser_draw(App *a, Surf *s)
{
    Browser *b = &a->br;
    char t[48];
    const char *rel = b->root[0] ? b->dir + strlen(b->root) : "";
    const char *base = strrchr(rel, '/');
    int tb = TB, tx = SX(196), tw = s->w - 2 - tx;
    ui_titlebar_to(s, a->brKits ? "Kits" : "Samples", base && base[1] ? base + 1 : "", SX(152) - 2);
    ui_button(s, SX(152), tb + 1, SX(42), 13, a->brKits ? "Samples" : "Kits", a->brKits);
    snprintf(t, sizeof(t), "> %s", a->brTarget ? "Playlist" : a->proj.ch[a->sel].name);
    gfx_round(s, tx, tb + 1, tw, 13, C_BORDER);
    gfx_grad(s, tx + 1, tb + 2, tw - 2, 11, HEXC(0x5A666E), HEXC(0x47525A));
    gfx_text_fit(s, F_SMALL, tx + 4, tb + 1, tw - 6, t, C_ACCENT);

    gfx_fill(s, 0, TITLE_H, s->w, DOCK_Y - TITLE_H, HEXC(0x2E363B));
    if (!storage_ok() || b->count == 0) {
        gfx_text_c(s, F_BODY, 0, s->w, SY(70), storage_ok() ? "No .wav files here" : "No SD card", C_TEXT_DIM);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(88), "Send WAVs from the Wi-Fi page (File > Wi-Fi)", C_TEXT_DIM);
    }
    for (int i = 0; i < VIS; i++) {
        int idx = a->brScroll + i;
        if (idx >= b->count) break;
        const BrEntry *e = &b->e[idx];
        int y = LIST_Y + i * ROW, sel = idx == b->sel;
        if (sel) {
            gfx_fill(s, 0, y, s->w - 4, ROW, HEXC(0x4A5860));
            gfx_fill(s, 0, y, 2, ROW, C_ACCENT);
        }
        int ry = y + RY;
        if (e->isDir == 3) {
            gfx_tri(s, 6, ry + 4, 11, 4, 2, C_ACCENT);
            gfx_tri(s, 8, ry + 2, 7, 8, 3, C_ACCENT);
        } else if (e->isDir) icon_folder(s, 6, ry + 1, sel);
        else icon_wave(s, 6, ry + 1);
        int loaded = (!e->isDir || e->isDir == 3) && a->brPreview[0] && strstr(a->brPreview, e->name) != NULL;
        gfx_text_fit(s, F_BODY, 21, ry, s->w - 30, e->isDir == 2 ? ".." : e->name,
                e->isDir == 3 ? (sel ? HEXC(0xFFFFFF) : C_TEXT)
                : e->isDir    ? HEXC(0xE6D3A3)
                              : (sel ? HEXC(0xFFFFFF) : C_TEXT));
        if (e->isDir == 3 && (idx + 1 >= b->count || b->e[idx + 1].isDir != 3)) gfx_hline(s, 4, y + ROW - 1, s->w - 12, HEXC(0x3E484F));
        if (loaded) gfx_disc(s, s->w - 10, y + ROW / 2, 2, C_GREEN);
    }
    ui_scrollbar(s, s->w - 4, LIST_Y, 4, VIS * ROW, a->brScroll, VIS, b->count);
    if (a->brKitN) {
        int ky = KIT_Y + (ROW + 2 - 13) / 2;
        gfx_fill(s, 0, KIT_Y, s->w, ROW + 2, HEXC(0x252C30));
        ui_button(s, 4, ky, SX(76) - 6, 13, "Demo loop", 0);
        snprintf(t, sizeof(t), "Load kit into rack (%d)", a->brKitN < 8 ? a->brKitN : 8);
        ui_button(s, SX(78), ky, s->w - 4 - SX(78), 13, t, 1);
    }
}

void browser_top(App *a, Surf *s)
{
    char t[64];
    int by = OV_Y + OV_H, bot = TOP_WY + TOP_WH;
    ui_window(s, TOP_WX, TOP_WY, TOP_WW, TOP_WH, a->brPreview[0] ? "Preview" : "Browser");
    ui_panel(s, OV_X, OV_Y, OV_W, OV_H);
    if (a->brPreview[0]) ui_wave(s, OV_X + 2, OV_Y + 2, OV_W - 4, OV_H - 4, audio_preview_wave(), HEXC(0x9CC7DA));
    else
        gfx_text_c(s, F_SMALL, OV_X, OV_W, OV_Y + OV_H / 2 - 6, a->brKits ? "Pick a kit, tap a sound to hear it" : "Tap a sound to hear it",
                HEXC(0x56626A));
    if (a->brPreview[0]) {
        const char *bn = strrchr(a->brPreview, '/');
        gfx_text_fit(s, F_BODY, OV_X + 1, by + 3, OV_W - 2, bn ? bn + 1 : a->brPreview, C_TEXT);
        uint32_t fr = audio_preview_frames(), rate = audio_preview_rate();
        if (rate) {
            snprintf(t, sizeof(t), "%lu.%02lus   %lu Hz   %lu KB in RAM", (unsigned long)(fr / rate),
                    (unsigned long)(fr * 100 / rate % 100), (unsigned long)rate, (unsigned long)(fr * 2 / 1024));
            gfx_text(s, F_SMALL, OV_X + 1, by + 19, t, C_TEXT);
        }
    }
    if (a->brInfo[0]) gfx_text_fit(s, F_SMALL, OV_X + 1, by + 33, OV_W - 2, a->brInfo, C_ACCENT);

    uint32_t used = audio_ram_used(), bud = audio_ram_budget();
    snprintf(t, sizeof(t), "RAM %lu / %lu KB", (unsigned long)(used / 1024), (unsigned long)(bud / 1024));
    int rx = TX(130), rw = TW - 10 - rx;
    gfx_text(s, F_SMALL, OV_X + 1, bot - 20, t, HEXC(0x6E7A82));
    gfx_fill(s, rx, bot - 16, rw, 4, HEXC(0x161B1D));
    if (bud) gfx_fill(s, rx, bot - 16, (int)((uint64_t)used * rw / bud), 4, used > bud * 9 / 10 ? C_REC : C_GREEN);
}

static void activate(App *a, int load)
{
    Browser *b = &a->br;
    if (b->count == 0) return;
    char path[DSFL_PATH_MAX];
    const BrEntry *e = &b->e[b->sel];
    if (e->isDir && e->isDir != 3) {
        browser_activate(b, path, sizeof(path));
        snprintf(a->lastBrowseDir, sizeof(a->lastBrowseDir), "%s", b->dir);
        a->brScroll = 0;
        kit_scan(a);
        return;
    }
    if (!browser_activate(b, path, sizeof(path))) return;
    if (load || !strcmp(path, a->brPreview)) {
        if (a->brTarget) {
            int ch = act_import_audio(a, path);
            if (ch >= 0) {
                a->brTarget = 0;
                a->plBrushAudio = ch;
                act_set_view(a, VIEW_PLAYLIST);
                app_status(a, "Tap the playlist to place the audio clip");
            }
            return;
        }
        if (act_load_sample(a, a->sel, path)) {
            snprintf(a->brInfo, sizeof(a->brInfo), "Loaded into %s", a->proj.ch[a->sel].name);
            browser_add_recent(b, path);
            act_save_recent(a);
            act_audition(a, a->sel, 0);
        }
        return;
    }
    char err[48];
    if (audio_preview_file(path, err, sizeof(err))) {
        snprintf(a->brPreview, sizeof(a->brPreview), "%s", path);
        a->brInfo[0] = 0;
    } else {
        a->brPreview[0] = 0;
        snprintf(a->brInfo, sizeof(a->brInfo), "%s", err);
    }
}

static void keep_visible(App *a)
{
    if (a->br.sel < a->brScroll) a->brScroll = a->br.sel;
    if (a->br.sel >= a->brScroll + VIS) a->brScroll = a->br.sel - VIS + 1;
}

void browser_touch(App *a, Input *in)
{
    Browser *b = &a->br;
    if (in->tup) {
        if (a->drag == D_ROW) {
            int idx = a->dragA;
            if (idx < b->count) {
                b->sel = idx;
                activate(a, 0);
            }
            ui_mark_all(a);
        }
        a->drag = D_NONE;
        return;
    }
    if (in->tdown) {
        a->drag = D_NONE;
        if (in->ty < TITLE_H) {
            if (in->tx >= SX(152) && in->tx < SX(152) + SX(42)) {
                a->brKits = !a->brKits;
                browser_enter(a);
                ui_mark_all(a);
                return;
            }
            if (in->tx >= SX(196) && b->count && (!b->e[b->sel].isDir || b->e[b->sel].isDir == 3)) {
                activate(a, 1);
                ui_mark_all(a);
            }
            return;
        }
        if (a->brKitN && in->ty >= KIT_Y && in->ty < KIT_Y + ROW + 2) {
            char p[DSFL_PATH_MAX + 16], err[48];
            if (in->tx < SX(76)) {
                snprintf(p, sizeof(p), "%s/demo.wav", b->dir);
                if (audio_preview_file(p, err, sizeof(err))) {
                    snprintf(a->brPreview, sizeof(a->brPreview), "%s", p);
                    a->brInfo[0] = 0;
                } else snprintf(a->brInfo, sizeof(a->brInfo), "Demo: %s", err);
            } else act_load_kit(a, b->dir);
            ui_mark_all(a);
            return;
        }
        int i = (in->ty - LIST_Y) / ROW;
        if (in->ty < LIST_Y || i >= VIS) return;
        a->drag = D_ROW;
        a->dragA = a->brScroll + i;
        a->dragB = a->brScroll;
        return;
    }
    int dy = in->ty - in->startY;
    if (a->drag == D_ROW && (dy > 6 || dy < -6)) a->drag = D_SCROLL;
    if (a->drag == D_SCROLL) {
        int maxS = b->count - VIS;
        if (maxS < 0) maxS = 0;
        int sc = a->dragB - dy / ROW;
        a->brScroll = sc < 0 ? 0 : sc > maxS ? maxS : sc;
        a->dirtyBot = 1;
    }
}

void browser_keys(App *a, Input *in)
{
    Browser *b = &a->br;
    if (in->rep & KEY_UP) {
        browser_move(b, -1);
        keep_visible(a);
        ui_mark_all(a);
    }
    if (in->rep & KEY_DOWN) {
        browser_move(b, 1);
        keep_visible(a);
        ui_mark_all(a);
    }
    if (in->down & KEY_A) {
        activate(a, 1);
        ui_mark_all(a);
    }
    if (in->down & KEY_Y) {
        activate(a, 0);
        ui_mark_all(a);
    }
    if (in->down & KEY_B) {
        if (strcmp(b->dir, b->root) != 0) {
            browser_up(b);
            snprintf(a->lastBrowseDir, sizeof(a->lastBrowseDir), "%s", b->dir);
            kit_scan(a);
            keep_visible(a);
        } else {
            act_set_view(a, a->brTarget ? VIEW_PLAYLIST : VIEW_RACK);
            a->brTarget = 0;
        }
        ui_mark_all(a);
    }
}
