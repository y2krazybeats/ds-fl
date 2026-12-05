// libnds/maxmod/libfat API used by DS-FL (see tests/stubs/*.h), on top of libctru.
// Same idea as tests/sim.c: the app code stays DS code, only this file knows the 3DS.
#include <3ds.h>
#include <dirent.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
// libctru aliases these names to its hid* calls; we define the libnds versions ourselves.
#undef scanKeys
#undef keysHeld
#undef keysDown
#undef touchRead

// --- types and constants copied from tests/stubs (can't include it: KEY_* clash with 3ds.h)
typedef void (*VoidFn)(void);
typedef struct {
    u16 rawx, rawy, px, py, z1, z2;
} DsTouch;
typedef unsigned int mm_word;
typedef void *mm_addr;
typedef mm_word (*mm_stream_func)(mm_word length, mm_addr dest, int format);
typedef struct {
    mm_word sampling_rate, buffer_length;
    mm_stream_func callback;
    mm_word format, timer;
    bool manual;
} mm_stream;
typedef struct {
    mm_word mod_count, samp_count;
    mm_addr mem_bank;
    mm_word fifo_channel;
} mm_ds_system;
#define DS_KEY_TOUCH 4096
#define MM_STREAM_16BIT_STEREO 3

int g_dsfl_main_on_top;

// --- the "interrupt" lock. On DS, app_lock() masks IRQs so the audio timer IRQ can't run.
// Here the audio thread takes this same lock around the stream callback: same guarantee.
static RecursiveLock s_irq;
static int s_irqInit;
static void irq_lock_init(void)
{
    if (!s_irqInit) {
        RecursiveLock_Init(&s_irq);
        s_irqInit = 1;
    }
}
// DS semantics: enter returns the old IME (1 only for the outermost call), and only
// leave(1) re-enables IRQs. app_lock() nests enters and calls leave once, with that 1:
// so leave(1) drops every level held, leave(0) does nothing.
static int s_irqDepth; // touched only by the lock owner
int enterCriticalSection(void)
{
    irq_lock_init();
    RecursiveLock_Lock(&s_irq);
    return ++s_irqDepth == 1;
}
void leaveCriticalSection(int old)
{
    if (!old) return;
    // Read the depth before unlocking: once free, the higher-priority audio thread can take
    // the lock and bump s_irqDepth before we look at it again.
    int n = s_irqDepth;
    s_irqDepth = 0;
    while (n--) RecursiveLock_Unlock(&s_irq);
}

// --- boot status on the bottom screen: a message and an optional progress bar (total > 0).
// Main thread only (it draws). The splash repaints the whole bottom screen on its next frames.
#include "gfx.h"
extern Surf g_bot;
void ui_rows(const Surf *s, int y0, int y1);
void ui_present(int bot, int top);
#define ST_Y (GH - 36)
static void boot_status(const char *msg, int done, int total)
{
    gfx_fill(&g_bot, 0, ST_Y, g_bot.w, GH - ST_Y, RGBC(24, 24, 32));
    gfx_text_c(&g_bot, F_SMALL, 0, g_bot.w, ST_Y + 6, msg, RGBC(255, 255, 255));
    if (total > 0) {
        int bx = (g_bot.w - 200) / 2;
        gfx_rect(&g_bot, bx, ST_Y + 22, 200, 8, RGBC(160, 160, 176));
        gfx_fill(&g_bot, bx + 2, ST_Y + 24, 196 * done / total, 4, RGBC(255, 160, 40));
    }
    ui_rows(&g_bot, ST_Y, GH);
    ui_present(1, 0);
}

// --- system
bool isDSiMode(void) { return true; } // Old 3DS beats the DSi on CPU and RAM: use the big budgets.
bool setCpuClock(bool speed)
{
    osSetSpeedupEnable(speed); // New 3DS only, no-op on Old 3DS
    return true;
}
void defaultExceptionHandler(void) {}
void DC_FlushRange(const void *base, u32 size) { (void)base, (void)size; }

void swiWaitForVBlank(void)
{
    // ponytail: hard exit when HOME/power asks to close; save-before-quit can hook here later.
    if (!aptMainLoop()) exit(0);
    gspWaitForVBlank();
}
void swiWaitForIRQ(void) { swiWaitForVBlank(); }
void irqSet(u32 irq, VoidFn h) { (void)irq, (void)h; }
void irqEnable(u32 irq) { (void)irq; }

// --- timers: DS timers count BUS_CLOCK / divider. The ARM11 tick is exactly 8x BUS_CLOCK.
static const u8 s_divShift[4] = { 0, 6, 8, 10 };
static u8 s_timerShift[4];
void timerStart(int t, int divider, u16 ticks, VoidFn cb)
{
    (void)ticks, (void)cb;
    s_timerShift[t & 3] = s_divShift[divider & 3];
}
u16 timerTick(int t) { return (u16)(svcGetSystemTick() >> (3 + s_timerShift[t & 3])); }

// --- input: 3DS bits 0..11 match the DS (A B Select Start Right Left Up Down R L X Y).
static u32 s_down, s_held, s_rep;
static int s_repDelay = 30, s_repRate = 6, s_repCount;
static u32 ds_keys(u32 k)
{
    u32 d = k & 0xFFF;
    d |= (k >> 24) & 0xF0; // circle pad right/left/up/down (bits 28..31) -> D-pad (4..7)
    if (k & KEY_TOUCH) d |= DS_KEY_TOUCH;
    return d;
}
void scanKeys(void)
{
    hidScanInput();
    u32 old = s_held;
    s_held = ds_keys(hidKeysHeld());
    s_down = s_held & ~old;
    // libnds keysDownRepeat: new presses, then held keys again after a delay, every N frames.
    s_rep = s_down;
    if (s_down || !s_held) s_repCount = s_repDelay;
    else if (--s_repCount <= 0) {
        s_rep = s_held;
        s_repCount = s_repRate;
    }
}
u32 keysDown(void) { return s_down; }
u32 keysHeld(void) { return s_held; }
u32 keysDownRepeat(void) { return s_rep; }
void keysSetRepeat(u8 delay, u8 repeat)
{
    s_repDelay = delay;
    s_repRate = repeat;
}
void touchRead(DsTouch *d)
{
    touchPosition t;
    hidTouchRead(&t);
    int x = t.px, y = t.py; // g_bot is laid out 1:1 for the bottom screen (DSFL_WIDE)
    x = x < 0 ? 0 : x > BW - 1 ? BW - 1 : x;
    y = y < 0 ? 0 : y > GH - 1 ? GH - 1 : y;
    memset(d, 0, sizeof(*d));
    d->px = d->rawx = (u16)x;
    d->py = d->rawy = (u16)y;
}

// --- screens: handled by ui_3ds.c, the DS video calls are no-ops.
// Syrum's screen swap: g_bot (its editor) goes to the top screen and takes its width.
void lcdMainOnBottom(void)
{
    g_dsfl_main_on_top = 0;
    g_bot.w = BW;
}
void lcdMainOnTop(void)
{
    g_dsfl_main_on_top = 1;
    g_bot.w = TW;
}
void videoSetMode(u32 m) { (void)m; }
void videoSetModeSub(u32 m) { (void)m; }
void vramSetBankA(int a) { (void)a; }
void vramSetBankC(int c) { (void)c; }
u16 VRAM_A[1];
int bgInitSub(int l, int t, int s, int m, int ti)
{
    (void)l, (void)t, (void)s, (void)m, (void)ti;
    return 0;
}
u16 *bgGetGfxPtr(int id)
{
    (void)id;
    return VRAM_A;
}
void dmaCopy(const void *src, void *dst, u32 size) { memcpy(dst, src, size); }
void dmaCopyWords(int ch, const void *src, void *dst, u32 size)
{
    (void)ch;
    memcpy(dst, src, size);
}

// --- sound: maxmod stream -> NDSP channel 0 fed by a thread.
#define NBUF 4
static ndspWaveBuf s_wb[NBUF];
static int16_t *s_pcm;
static mm_stream s_st;
static Thread s_thr;
static LightEvent s_ev;
static volatile int s_run;
static int s_ndspOk;

void soundEnable(void) {}
void soundKill(int id) { (void)id; }
int soundPlaySample(const void *data, int format, u32 size, u16 freq, u8 vol, u8 pan, bool loop, u16 lp)
{
    (void)data, (void)format, (void)size, (void)freq, (void)vol, (void)pan, (void)loop, (void)lp;
    return -1;
}

static void ndsp_cb(void *arg)
{
    (void)arg;
    LightEvent_Signal(&s_ev);
}

static void audio_thread(void *arg)
{
    (void)arg;
    while (s_run) {
        for (int i = 0; i < NBUF; i++) {
            ndspWaveBuf *w = &s_wb[i];
            if (w->status != NDSP_WBUF_FREE && w->status != NDSP_WBUF_DONE) continue;
            int ime = enterCriticalSection();
            s_st.callback(s_st.buffer_length, w->data_pcm16, MM_STREAM_16BIT_STEREO);
            leaveCriticalSection(ime);
            DSP_FlushDataCache(w->data_pcm16, s_st.buffer_length * 4);
            ndspChnWaveBufAdd(0, w);
        }
        LightEvent_Wait(&s_ev);
    }
}

bool mmInit(mm_ds_system *s)
{
    (void)s;
    if (!s_ndspOk) {
        boot_status("Starting audio...", 0, 0);
        Result r = ndspInit(); // needs sdmc:/3ds/dspfirm.cdc on real hardware
        if (R_SUCCEEDED(r)) {
            s_ndspOk = 1;
            atexit(ndspExit);
        }
    }
    return s_ndspOk;
}

void mmStreamOpen(mm_stream *s)
{
    if (!s_ndspOk) return;
    s_st = *s;
    u32 len = s_st.buffer_length;
    if (!s_pcm) s_pcm = linearAlloc(NBUF * len * 4); // len is always STREAM_LEN
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, (float)s_st.sampling_rate);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    memset(s_wb, 0, sizeof(s_wb));
    for (int i = 0; i < NBUF; i++) {
        s_wb[i].data_pcm16 = s_pcm + i * len * 2;
        s_wb[i].nsamples = len;
    }
    LightEvent_Init(&s_ev, RESET_ONESHOT);
    ndspSetCallback(ndsp_cb, NULL);
    s_run = 1;
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    s_thr = threadCreate(audio_thread, NULL, 16 * 1024, prio - 1, -2, false);
    boot_status("Loading kit...", 0, 0);
}

void mmStreamClose(void)
{
    if (!s_thr) return;
    s_run = 0;
    LightEvent_Signal(&s_ev);
    threadJoin(s_thr, U64_MAX);
    threadFree(s_thr);
    s_thr = NULL;
    ndspChnReset(0);
}

// --- storage: the .cia carries the default sounds in romfs:/dsfl. Copy every file the SD
// card doesn't have yet, never overwrite (the user may have edited or replaced them).
static void romfs_exit(void) { romfsExit(); }

static void copy_file(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    if (!in) return;
    FILE *out = fopen(dst, "wb");
    if (out) {
        static char buf[64 * 1024];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, n, out);
        fclose(out);
    }
    fclose(in);
}

// dst == NULL: only count the files (for the progress bar).
static int s_seen, s_total;
static void seed_dir(const char *src, const char *dst)
{
    DIR *d = opendir(src);
    if (!d) return;
    if (dst) mkdir(dst, 0777);
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char s[512], t[512];
        snprintf(s, sizeof(s), "%s/%s", src, e->d_name);
        snprintf(t, sizeof(t), "%s/%s", dst ? dst : "", e->d_name);
        struct stat st;
        if (e->d_type == DT_DIR) seed_dir(s, dst ? t : NULL);
        else if (!dst) s_total++;
        else {
            if (stat(t, &st) != 0) copy_file(s, t);
            if (++s_seen % 8 == 0) {
                if (!aptMainLoop()) exit(0); // keep HOME/power working during the long copy
                char m[64];
                snprintf(m, sizeof(m), "First launch: installing sounds %d/%d", s_seen, s_total);
                boot_status(m, s_seen, s_total);
            }
        }
    }
    closedir(d);
}

// The walk over ~1100 files is slow on the 3DS SD: do it once per build, marked by this file.
#define SEED_MARK "sdmc:/dsfl/.seeded"
static const char s_build[] = __DATE__ " " __TIME__;

bool fatInitDefault(void)
{
    boot_status("Starting...", 0, 0);
    if (R_FAILED(romfsInit())) {
        boot_status("romfsInit failed", 0, 0);
        return true;
    }
    atexit(romfs_exit);
    char mark[32] = "";
    FILE *f = fopen(SEED_MARK, "r");
    if (f) {
        if (!fgets(mark, sizeof(mark), f)) mark[0] = 0;
        fclose(f);
    }
    if (strcmp(mark, s_build) != 0) {
        boot_status("First launch: preparing sounds...", 0, 0);
        seed_dir("romfs:/dsfl", NULL);
        seed_dir("romfs:/dsfl", "sdmc:/dsfl");
        if ((f = fopen(SEED_MARK, "w"))) fputs(s_build, f), fclose(f);
    }
    return true;
}
