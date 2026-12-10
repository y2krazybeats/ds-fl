#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "audio_ds.h"
#include "export.h"
#include "storage.h"
#include "ui.h"
#include "views.h"

#define MIC_RATE 16000
#define HALF 256
#define MAX_BYTES (4u * 1024 * 1024)

enum { R_IDLE = 1, R_COUNT, R_REC, R_EDIT };

static int16_t s_dbl[HALF * 2] __attribute__((aligned(32)));
static int16_t *s_take;
static volatile uint32_t s_len;
static uint32_t s_cap, s_t0, s_t1;
static volatile int s_peak;
static volatile int s_state;
static int s_count = 1, s_metro = 1, s_wasMetro, s_drag, s_micOn;
static int8_t s_lo[240], s_hi[240];
static App *s_app;
static uint32_t probe_room(void);
static uint32_t s_room;

static void mic_cb(void *buf, int length)
{
    DC_InvalidateRange(buf, (u32)length);
    const int16_t *d = (const int16_t *)buf;
    int n = length / 2, pk = 0;
    for (int i = 0; i < n; i++) {
        int v = d[i] < 0 ? -d[i] : d[i];
        if (v > pk) pk = v;
    }
    if (pk > s_peak) s_peak = pk;
    if (s_state == R_COUNT && s_app && s_app->tr.playing && !s_app->tr.countIn) s_state = R_REC;
    if (s_state != R_REC || !s_take) return;
    uint32_t room = s_cap - s_len, k = (uint32_t)n < room ? (uint32_t)n : room;
    memcpy(s_take + s_len, d, k * 2);
    s_len += k;
}

static void mic_on(void)
{
    if (s_micOn) return;
    memset(s_dbl, 0, sizeof(s_dbl));
    DC_FlushRange(s_dbl, sizeof(s_dbl));
    s_micOn = soundMicRecord(s_dbl, sizeof(s_dbl), MicFormat_12Bit, MIC_RATE, mic_cb) != 0;
}

static void mic_off(void)
{
    if (!s_micOn) return;
    soundMicOff();
    s_micOn = 0;
}

static void drop_take(void)
{
    audio_preview_mem(NULL, 0, 0);
    free(s_take);
    s_take = NULL;
    s_len = s_cap = 0;
}

void rec_open(App *a)
{
    s_app = a;
    if (a->tr.playing) audio_stop();
    a->recOpen = 1;
    a->dd = 0;
    a->plugOpen = 0;
    a->tweak = 0;
    s_state = R_IDLE;
    s_peak = 0;
    drop_take();
    s_room = probe_room();
    mic_on();
    if (!s_micOn) app_status(a, "The mic didn't start");
    else app_status(a, "Mic is live: tap REC");
    ui_mark_all(a);
}

static void close_rec(App *a)
{
    mic_off();
    if (s_state == R_COUNT || s_state == R_REC) {
        audio_stop();
        a->proj.metro = (uint8_t)s_wasMetro;
    }
    drop_take();
    s_state = 0;
    a->recOpen = 0;
    ui_mark_all(a);
}

static uint32_t budget(void)
{
    uint32_t used = audio_ram_used(), all = audio_ram_budget();
    uint32_t free = all > used + 256 * 1024 ? all - used - 256 * 1024 : 0;
    if (free > MAX_BYTES) free = MAX_BYTES;
    return free < s_room ? free : s_room;
}

static uint32_t probe_room(void)
{
    uint32_t bytes = MAX_BYTES;
    while (bytes >= MIC_RATE * 2) {
        void *p = malloc(bytes + 128 * 1024);
        if (p) {
            free(p);
            return bytes;
        }
        bytes = bytes * 3 / 4;
    }
    return 0;
}

static int seconds_left(void)
{
    uint32_t cap = s_take ? s_cap : budget() / 2;
    return (int)((cap - (s_take ? s_len : 0)) / MIC_RATE);
}

static void start_take(App *a)
{
    uint32_t bytes = budget() & ~3u;
    s_take = NULL;
    while (bytes >= MIC_RATE * 2 && !(s_take = (int16_t *)malloc(bytes))) bytes = (bytes * 3 / 4) & ~3u;
    if (!s_take) {
        app_popup(a, "Not enough memory", "There's no room for a take.", "Delete a big sample or two", "and try again.");
        return;
    }
    s_cap = bytes / 2;
    s_len = 0;
    s_wasMetro = a->proj.metro;
    a->proj.metro = (uint8_t)s_metro;
    s_state = s_count ? R_COUNT : R_REC;
    audio_play_ex(s_count, a->proj.songMode ? a->proj.playFrom : 0);
    app_status(a, s_count ? "Count-in: 1 bar..." : "Recording");
}

static void overview(void)
{
    for (int x = 0; x < 240; x++) {
        uint32_t i0 = (uint32_t)((uint64_t)s_len * (uint32_t)x / 240), i1 = (uint32_t)((uint64_t)s_len * (uint32_t)(x + 1) / 240);
        int lo = 0, hi = 0;
        for (uint32_t i = i0; i < i1; i++) {
            int v = s_take[i] >> 8;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        s_lo[x] = (int8_t)lo;
        s_hi[x] = (int8_t)hi;
    }
}

static void stop_take(App *a)
{
    audio_stop();
    a->proj.metro = (uint8_t)s_wasMetro;
    s_state = R_EDIT;
    if (s_len < MIC_RATE / 10) {
        drop_take();
        s_state = R_IDLE;
        app_status(a, "That take was too short");
        return;
    }
    mic_off();
    s_t0 = 0;
    s_t1 = s_len;
    overview();
    app_status(a, "Drag the ends to trim, then Save");
}

void rec_sleep(App *a, int waking)
{
    if (!a->recOpen) return;
    if (waking) {
        if (s_state == R_IDLE) mic_on();
        return;
    }
    if (s_state == R_REC && s_len >= MIC_RATE / 10) stop_take(a);
    else if (s_state == R_COUNT || s_state == R_REC) {
        audio_stop();
        a->proj.metro = (uint8_t)s_wasMetro;
        drop_take();
        s_state = R_IDLE;
    }
    mic_off();
}

static void normalize(App *a)
{
    if (s_t1 <= s_t0) return;
    int64_t sum = 0;
    for (uint32_t i = s_t0; i < s_t1; i++) sum += s_take[i];
    int dc = (int)(sum / (int64_t)(s_t1 - s_t0)), pk = 1;
    for (uint32_t i = s_t0; i < s_t1; i++) {
        int v = s_take[i] - dc;
        if (v < 0) v = -v;
        if (v > pk) pk = v;
    }
    int32_t g = (int32_t)(29000LL * 4096 / pk);
    for (uint32_t i = s_t0; i < s_t1; i++) {
        int32_t v = (int32_t)(((int64_t)(s_take[i] - dc) * g) >> 12);
        s_take[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    overview();
    app_status(a, "Normalized: loud and clear");
}

static void save(App *a)
{
    if (!storage_ok()) {
        app_status(a, "No SD card - can't save the take");
        return;
    }
    if (a->proj.numChannels >= DSFL_CHANNELS) {
        app_popup(a, "Channel rack is full", "16 channels is the most.", "Delete one to drop the take in.", NULL);
        return;
    }
    char dir[DSFL_PATH_MAX], rel[DSFL_PATH_MAX], full[DSFL_PATH_MAX + 32];
    snprintf(dir, sizeof(dir), "%s/recordings", storage_root());
    mkdir(dir, 0777);
    int k = 1;
    struct stat st;
    for (; k < 1000; k++) {
        snprintf(rel, sizeof(rel), "recordings/take_%02d.wav", k);
        snprintf(full, sizeof(full), "%s/%s", storage_root(), rel);
        if (stat(full, &st) != 0) break;
    }
    uint32_t n = s_t1 - s_t0, fade = MIC_RATE / 200;
    if (n > 2 * fade) {
        for (uint32_t i = 0; i < fade; i++) {
            s_take[s_t0 + i] = (int16_t)((int32_t)s_take[s_t0 + i] * (int32_t)i / (int32_t)fade);
            s_take[s_t1 - 1 - i] = (int16_t)((int32_t)s_take[s_t1 - 1 - i] * (int32_t)i / (int32_t)fade);
        }
    }
    if (!wav_write_mono16(full, s_take + s_t0, n, MIC_RATE)) {
        app_status(a, "Write failed (SD full?)");
        return;
    }
    drop_take();
    s_state = 0;
    a->recOpen = 0;
    int ch = act_add_channel(a, CH_SAMPLER, KIT_PERC);
    if (ch >= 0 && !act_load_sample(a, ch, rel)) {
        app_lock();
        engine_channel_delete(&a->proj, ch);
        app_unlock();
        audio_channels_shifted(ch);
        app_popup(a, "Take saved, not loaded", "It's in dsfl/recordings, but there", "isn't enough memory to play it.",
                "Free some and load it from the browser.");
        ui_mark_all(a);
        return;
    }
    if (ch >= 0) {
        char cn[16];
        snprintf(cn, sizeof(cn), "Take %d", k % 100);
        memcpy(a->proj.ch[ch].name, cn, DSFL_NAME_MAX - 1);
        a->proj.ch[ch].name[DSFL_NAME_MAX - 1] = 0;
        a->proj.ch[ch].kit = KIT_NONE;
        act_select_channel(a, ch);
    }
    act_set_view(a, VIEW_RACK);
    char m[48];
    snprintf(m, sizeof(m), "Saved take_%02d.wav to a new channel", k);
    app_status(a, m);
    ui_mark_all(a);
}

#define MT_Y 40
#define WV_Y 62
#define WV_H 70
#define BT_Y 140

static void meter(Surf *s, int y, int pk)
{
    int w = 200, x = 28, lv = pk * w / 32768;
    gfx_fill(s, x, y, w, 10, HEXC(0x161B1D));
    for (int i = 0; i < lv; i += 4) gfx_fill(s, x + i, y + 1, 3, 8, i > w * 85 / 100 ? C_REC : i > w * 60 / 100 ? HEXC(0xE6C34A) : C_GREEN);
}

void rec_draw(App *a, Surf *s)
{
    char t[48];
    gfx_fill(s, 0, 0, GW, DOCK_Y, C_WIN);
    ui_titlebar_to(s, "Mic recording", NULL, GW - 16);
    ui_close(s, GW - 7, 7);
    if (s_state != R_EDIT) {
        ui_button(s, COL_X, 18, 72, 15, s_count ? "Count-in: on" : "Count-in: off", s_count);
        ui_button(s, COL_X + 76, 18, 72, 15, s_metro ? "Metro: on" : "Metro: off", s_metro);
        snprintf(t, sizeof(t), "%d BPM", a->proj.bpm);
        gfx_text_r(s, F_SMALL, 248, 19, t, C_TEXT_DIM);
        gfx_text(s, F_SMALL, COL_X, MT_Y - 1, "IN", C_TEXT_DIM);
        meter(s, MT_Y, s_peak);
        int rec = s_state == R_REC, cnt = s_state == R_COUNT;
        int cx = GW / 2, cy = 96;
        gfx_disc(s, cx, cy, 25, C_BORDER);
        gfx_disc(s, cx, cy, 23, rec || cnt ? HEXC(0x5A2A26) : HEXC(0x4A555D));
        if (rec) gfx_fill(s, cx - 8, cy - 8, 16, 16, C_REC);
        else gfx_disc(s, cx, cy, 11, cnt ? HEXC(0xE6C34A) : C_REC);
        const char *what = rec ? "Recording - tap to stop" : cnt ? "Count-in..." : "Tap to record";
        gfx_text_c(s, F_SMALL, 0, GW, cy + 28, what, rec ? C_REC : C_TEXT);
        uint32_t secs = s_len / MIC_RATE;
        if (rec) snprintf(t, sizeof(t), "%lu:%02lu   %d s left", (unsigned long)(secs / 60), (unsigned long)(secs % 60), seconds_left());
        else snprintf(t, sizeof(t), "Room for about %d s", seconds_left());
        gfx_text_c(s, F_SMALL, 0, GW, cy + 42, t, C_TEXT_DIM);
        gfx_text_c(s, F_SMALL, 0, GW, 160, "16 kHz mono, saved to dsfl/recordings", C_TEXT_DIM);
        return;
    }
    snprintf(t, sizeof(t), "Take: %lu.%lu s", (unsigned long)((s_t1 - s_t0) / MIC_RATE),
            (unsigned long)((s_t1 - s_t0) % MIC_RATE * 10 / MIC_RATE));
    gfx_text(s, F_SMALL, COL_X, 19, t, C_ACCENT);
    gfx_text_r(s, F_SMALL, 248, 19, "Drag the ends to trim", C_TEXT_DIM);
    ui_panel(s, 7, WV_Y - 26, 242, WV_H + 2);
    int mid = WV_Y - 25 + WV_H / 2, x0 = 8 + (int)((uint64_t)s_t0 * 240 / s_len), x1 = 8 + (int)((uint64_t)s_t1 * 240 / s_len);
    for (int x = 0; x < 240; x++) {
        int y0 = mid - s_hi[x] * (WV_H / 2 - 2) / 128, y1 = mid - s_lo[x] * (WV_H / 2 - 2) / 128;
        int in = 8 + x >= x0 && 8 + x < x1;
        gfx_vline(s, 8 + x, y0, y1 - y0 + 1, in ? HEXC(0xE0807A) : HEXC(0x5A4A48));
    }
    gfx_fill(s, x0 - 1, WV_Y - 25, 2, WV_H, C_GREEN);
    gfx_fill(s, x1 - 1, WV_Y - 25, 2, WV_H, C_REC);
    gfx_fill(s, x0 - 3, WV_Y - 25 + WV_H - 8, 6, 8, C_GREEN);
    gfx_fill(s, x1 - 3, WV_Y - 25 + WV_H - 8, 6, 8, C_REC);
    static const char *lb[4] = { "Play", "Normalize", "Retake", "Save" };
    static const int bx[5] = { 8, 58, 124, 178, 248 };
    for (int i = 0; i < 4; i++) ui_button(s, bx[i], BT_Y - 26, bx[i + 1] - bx[i] - 4, 18, lb[i], i == 3);
    gfx_text_c(s, F_SMALL, 0, GW, BT_Y + 4, "Save drops it into a new sampler channel", C_TEXT_DIM);
}

int rec_tick(App *a)
{
    if (!a->recOpen) return 0;
    static int lastPk, lastSec, lastState;
    int pk = s_peak;
    s_peak = pk * 7 / 8;
    int sec = (int)(s_len / MIC_RATE);
    if (s_state == R_REC && a->statusTimer < 30) app_status(a, "Recording: tap the button to stop");
    if (s_state == R_REC && s_len >= s_cap) {
        stop_take(a);
        app_status(a, "Memory is full: take stopped");
    }
    if (s_state != R_EDIT && (pk / 600 != lastPk / 600 || sec != lastSec || s_state != lastState)) {
        lastPk = pk;
        lastSec = sec;
        lastState = s_state;
        a->dirtyBot = 1;
        return 1;
    }
    lastState = s_state;
    return 0;
}

void rec_input(App *a, Input *in)
{
    s_app = a;
    if (in->down & KEY_B) {
        close_rec(a);
        return;
    }
    if (in->tup) {
        s_drag = 0;
        return;
    }
    int x = in->tx, y = in->ty;
    if (in->tdown && y < TITLE_H && x >= GW - 16) {
        close_rec(a);
        return;
    }
    if (s_state != R_EDIT) {
        if (!in->tdown) return;
        if (y >= 18 && y < 33 && s_state == R_IDLE) {
            if (x >= COL_X && x < COL_X + 72) s_count ^= 1;
            else if (x >= COL_X + 76 && x < COL_X + 148) s_metro ^= 1;
            a->dirtyBot = 1;
            return;
        }
        if (y >= 66 && y < 128 && x >= GW / 2 - 40 && x < GW / 2 + 40) {
            if (s_state == R_IDLE) start_take(a);
            else if (s_state == R_REC) stop_take(a);
            else {
                audio_stop();
                a->proj.metro = (uint8_t)s_wasMetro;
                drop_take();
                s_state = R_IDLE;
                app_status(a, "Count-in cancelled");
            }
            a->dirtyBot = 1;
        }
        return;
    }
    int x0 = 8 + (int)((uint64_t)s_t0 * 240 / s_len), x1 = 8 + (int)((uint64_t)s_t1 * 240 / s_len);
    if (in->tdown) {
        if (y >= WV_Y - 26 && y < WV_Y - 24 + WV_H) {
            int d0 = abs(x - x0), d1 = abs(x - x1);
            s_drag = d0 <= d1 ? 1 : 2;
        } else if (y >= BT_Y - 26 && y < BT_Y - 8) {
            if (x < 54) {
                audio_preview_mem(s_take + s_t0, s_t1 - s_t0, MIC_RATE);
            } else if (x < 120) normalize(a);
            else if (x < 174) {
                drop_take();
                s_state = R_IDLE;
                s_room = probe_room();
                mic_on();
                app_status(a, "Ready for another take");
            } else save(a);
            a->dirtyBot = 1;
            return;
        }
    }
    if (s_drag && in->touching) {
        int px = x < 8 ? 8 : x > 248 ? 248 : x;
        uint32_t pos = (uint32_t)((uint64_t)(px - 8) * s_len / 240);
        if (s_drag == 1 && pos + MIC_RATE / 20 < s_t1) s_t0 = pos;
        if (s_drag == 2 && pos > s_t0 + MIC_RATE / 20) s_t1 = pos > s_len ? s_len : pos;
        a->dirtyBot = 1;
    }
}
