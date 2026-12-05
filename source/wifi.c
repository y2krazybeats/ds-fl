#include <stdio.h>
#include <string.h>

#include "audio_ds.h"
#include "export.h"
#include "net.h"
#include "skin.h"
#include "storage.h"
#include "ui.h"
#include "views.h"
#include "web.h"

static char s_webWhat[48];
static void web_progress(int pct, void *u)
{
    (void)u;
    Surf *s = &g_bot;
    int x = (s->w - 200) / 2, y = SY(64);
    gfx_blend(s, 0, 0, s->w, GH, HEXC(0x000000), 8);
    ui_window(s, x, y, 200, 58, "Making it on the DS");
    gfx_text_fit(s, F_SMALL, x + 10, y + 20, 180, s_webWhat, C_TEXT);
    gfx_fill(s, x + 10, y + 34, 180, 8, HEXC(0x161B1D));
    if (pct >= 0) gfx_fill(s, x + 10, y + 34, (pct > 100 ? 100 : pct) * 180 / 100, 8, C_ACCENT);
    ui_present(1, 0);
}
static void web_busy(void *u, const char *what, int pct)
{
    App *a = (App *)u;
    snprintf(s_webWhat, sizeof(s_webWhat), "%s", what);
    web_progress(pct, a);
    ui_mark_all(a);
}
static int web_render(void *u, const Project *p, int solo, const char *path, char *err, int errLen)
{
    App *a = (App *)u;
    if (solo < 0) snprintf(s_webWhat, sizeof(s_webWhat), "Rendering the mix");
    else snprintf(s_webWhat, sizeof(s_webWhat), "Rendering stem: %.24s", p->ch[solo].name);
    int ok = audio_export_proj(p, solo, path, web_progress, a, err, errLen);
    ui_mark_all(a);
    return ok;
}

static int web_card(void *u, const char *path) { return share_write_png((const App *)u, path); }

static char s_webErr[48];
const char *web_start_error(void) { return s_webErr; }

void act_web_open(App *a)
{
    if (!storage_ok()) {
        app_status(a, "No SD card: the page needs it for the files");
        return;
    }
    if (a->tr.playing) audio_stop();
    a->fileOpen = 0;
    a->shareOpen = 0;
    a->dd = 0;
    a->webOpen = 1;
    ui_mark_all(a);
    int drawn = ui_draw(a);
    ui_present(drawn & 1, drawn & 2);
    net_begin();
    ui_mark_all(a);
}

static int s_webGotMidi, s_webGotWav, s_webGotBank, s_webGotProj;

void act_web_close(App *a)
{
    s_webErr[0] = 0;
    web_stop();
    net_end();
    a->webOpen = 0;
    if (s_webGotProj) app_status(a, "Project received: it's in your File list");
    else if (s_webGotMidi) app_status(a, "MIDI received: File > New... imports it");
    else if (s_webGotBank) app_status(a, "New sounds: + Add > My SoundFonts");
    else if (s_webGotWav) app_status(a, "WAVs received: Browser > Samples");
    else app_status(a, "Wi-Fi off");
    s_webGotMidi = s_webGotWav = s_webGotBank = s_webGotProj = 0;
    ui_mark_all(a);
}

static void web_got(void *user, const char *area, const char *path)
{
    (void)user;
    (void)path;
    if (!strcmp(area, "midi")) {
        s_webGotMidi++;
        act_midi_count(1);
    } else if (!strcmp(area, "samples")) s_webGotWav++;
    else if (!strcmp(area, "bankline")) {
        s_webGotBank++;
        audio_rescan_banks();
    } else if (!strcmp(area, "project")) {
        s_webGotProj++;
        act_songs_refresh();
    }
}

void wifi_tick(App *a)
{
    static int lastNet = -1, lastPct = -2, lastDraw;
    static char lastAct[64];
    net_poll();
    int st = net_state();
    if (st == NET_READY && !web_running()) {
        WebHooks h = { .render = web_render,
            .busy = web_busy,
            .card = web_card,
            .got = web_got,
            .user = a,
            .rate = (int)audio_rate(),
            .skin = skin_get() };
        char err[48];
        static int tries;
        if (!web_start(80, storage_root(), &h, err, sizeof(err))) {
            if (++tries % 60 == 1) snprintf(s_webErr, sizeof(s_webErr), "%s", err);
        } else {
            tries = 0;
            s_webErr[0] = 0;
        }
        ui_mark_all(a);
    }
    if (web_running()) web_poll(&a->proj);
    if (st != lastNet) {
        lastNet = st;
        ui_mark_all(a);
    }
    if (strcmp(lastAct, web_activity())) {
        snprintf(lastAct, sizeof(lastAct), "%s", web_activity());
        a->dirtyBot = 1;
    }
    int pct = web_sending();
    if (pct < 0) pct = web_receiving();
    if (pct != lastPct && (a->frameNo - lastDraw > 6 || pct < 0)) {
        lastPct = pct;
        lastDraw = a->frameNo;
        a->dirtyBot = 1;
    }
    if (st == NET_JOINING && (a->frameNo % 20) == 0) a->dirtyTop = 1;
}
