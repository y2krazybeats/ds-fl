#include <string.h>

#include "gfx.h"
#include "splash_ds.h"
#include "ui.h"
#include "views.h"

typedef struct {
    int16_t x, y, w, h;
} SplRect;

// The splash art is 256x192 (DS screen): centred on wider screens, edges extended.
#define SPW 256
#define SPH 192
#define SOX ((TW - SPW) / 2)
#define SOY ((GH - SPH) / 2)
#define ROW_X ((BW - SPL_ROW_W) / 2)
#define ROW_Y (SPL_ROW_Y + SOY)
#define BTN_Y (SPL_BTN_Y + SOY)
static Surf s_spl; // the art's window in g_top

static SplRect s_splOld[16];
static int s_splOldN, s_splBotFocus = -1, s_splFocus = 1;

void ui_splash_focus(int f) { s_splFocus = f ? 1 : 0; }

int ui_splash_hit(int x, int y)
{
    int x0 = ROW_X + SPL_ROW_W / 2 - SPL_BTN_GAP / 2 - SPL_BTN_W, x1 = ROW_X + SPL_ROW_W / 2 + SPL_BTN_GAP / 2;
    if (y < BTN_Y - 4 || y >= BTN_Y + SPL_BTN_H + 4) return -1;
    if (x >= x0 - 4 && x < x0 + SPL_BTN_W + 4) return 0;
    if (x >= x1 - 4 && x < x1 + SPL_BTN_W + 4) return 1;
    return -1;
}

static void spl_restore(const SplRect *r)
{
    int x0 = r->x < 0 ? 0 : r->x, x1 = r->x + r->w > SPW ? SPW : r->x + r->w;
    for (int y = r->y < 0 ? 0 : r->y; y < r->y + r->h && y < SPH; y++)
        if (x1 > x0) memcpy(&s_spl.px[y * GW + x0], &k_splTop[y * SPW + x0], (size_t)(x1 - x0) * 2);
}

static SplRect spl_note(int xq, int yq, int w, int h, const uint8_t *a, Col c, int fade16)
{
    int bx = xq >> 8, by = yq >> 8, fx = xq & 255, fy = yq & 255;
    for (int y = 0; y <= h; y++) {
        int yy = by + y;
        if (yy < 0 || yy >= SPH) continue;
        for (int x = 0; x <= w; x++) {
            int xx = bx + x;
            if (xx < 0 || xx >= SPW) continue;
            int a00 = (x > 0 && y > 0) ? a[(y - 1) * w + x - 1] : 0, a10 = (x < w && y > 0) ? a[(y - 1) * w + x] : 0;
            int a01 = (x > 0 && y < h) ? a[y * w + x - 1] : 0, a11 = (x < w && y < h) ? a[y * w + x] : 0;
            int top = a00 * fx + a10 * (256 - fx), bot = a01 * fx + a11 * (256 - fx);
            int al = (((top * fy + bot * (256 - fy)) >> 16) * fade16 + 8) >> 4;
            if (al) gfx_pixel_blend(&s_spl, xx, yy, c, al > 16 ? 16 : al);
        }
    }
    return (SplRect){ (int16_t)bx, (int16_t)by, (int16_t)(w + 1), (int16_t)(h + 1) };
}

static inline Col spl_lerp(Col p, Col q, int t)
{
    int r = (p & 31) + ((((q & 31) - (p & 31)) * t) >> 8);
    int g = ((p >> 5) & 31) + (((((q >> 5) & 31) - ((p >> 5) & 31)) * t) >> 8);
    int b = ((p >> 10) & 31) + (((((q >> 10) & 31) - ((p >> 10) & 31)) * t) >> 8);
    return (Col)(r | g << 5 | b << 10 | 0x8000);
}

static SplRect spl_fruit(int upQ8)
{
    int base = upQ8 >> 8, f = upQ8 & 255, y0 = SPL_FRUIT_Y - base - 1;
    for (int j = 0; j <= SPL_FRUIT; j++) {
        int yy = y0 + j;
        if (yy < 0 || yy >= SPH) continue;
        int ra = j - 1, rb = j;
        Col *d = &s_spl.px[yy * GW + SPL_FRUIT_X];
        for (int x = 0; x < SPL_FRUIT; x++) {
            int aa = ra >= 0 ? k_splFruitA[ra * SPL_FRUIT + x] : 0, ab = rb < SPL_FRUIT ? k_splFruitA[rb * SPL_FRUIT + x] : 0;
            if (!aa && !ab) continue;
            Col ca = ra >= 0 ? (Col)k_splFruit[ra * SPL_FRUIT + x] : 0, cb = rb < SPL_FRUIT ? (Col)k_splFruit[rb * SPL_FRUIT + x] : 0;
            int wa = aa * (256 - f), wb = ab * f, al = (wa + wb + 128) >> 8;
            Col c = !aa ? cb : !ab ? ca : spl_lerp(ca, cb, wb * 256 / (wa + wb));
            if (al >= 16) d[x] = c;
            else if (al) d[x] = gfx_mix(d[x], c, al);
        }
    }
    return (SplRect){ SPL_FRUIT_X, (int16_t)y0, SPL_FRUIT, SPL_FRUIT + 1 };
}

int ui_splash(int frame)
{
    int full = frame < 26;
    s_spl = gfx_sub(&g_top, SOX, SOY, SPW, SPH);
    if (full) {
        for (int y = 0; y < GH; y++) {
            int sy = y < SOY ? (y - SOY) & 3 : y >= SOY + SPH ? SPH - 4 + ((y - SOY) & 3) : y - SOY; // keep the 4-row stripes
            const uint16_t *r = &k_splTop[sy * SPW];
            Col *d = &g_top.px[y * GW];
            for (int x = 0; x < TW; x++) d[x] = r[x < SOX ? 0 : x >= SOX + SPW ? SPW - 1 : x - SOX];
        }
        s_splOldN = 0;
    } else
        for (int i = 0; i < s_splOldN; i++) {
            spl_restore(&s_splOld[i]);
            ui_rows(&s_spl, s_splOld[i].y, s_splOld[i].y + s_splOld[i].h);
        }
    static const struct {
        int16_t x, y, kind, delay;
    } k_note[] = {
        { 22, 124, 0, 0 },
        { 44, 140, 3, 25 },
        { 30, 98, 2, 50 },
        { 52, 118, 1, 75 },
        { 20, 146, 2, 100 },
        { 192, 128, 1, 12 },
        { 214, 142, 2, 38 },
        { 200, 104, 0, 62 },
        { 212, 120, 3, 88 },
        { 200, 150, 2, 112 },
        { 36, 132, 0, 150 },
        { 208, 136, 0, 170 },
    };
    static const uint8_t *k_na[4] = { k_splNote0, k_splNote1, k_splNote2, k_splNote3 };
    static const uint8_t k_nw[4] = { SPL_NOTE0_W, SPL_NOTE1_W, SPL_NOTE2_W, SPL_NOTE3_W };
    static const uint8_t k_nh[4] = { SPL_NOTE0_H, SPL_NOTE1_H, SPL_NOTE2_H, SPL_NOTE3_H };
    static const uint32_t k_nc[4] = { SPL_NOTE0_RGB, SPL_NOTE1_RGB, SPL_NOTE2_RGB, SPL_NOTE3_RGB };
    int n = 0;
    for (unsigned i = 0; i < sizeof(k_note) / sizeof(k_note[0]); i++) {
        int k = k_note[i].kind, len = 200;
        int t8 = ((frame + k_note[i].delay) % len) * 256 / len;
        int e8 = t8 * t8 / 256 * (768 - 2 * t8) / 256;
        int fade = t8 < 40 ? t8 * 15 / 40 : t8 > 200 ? (256 - t8) * 15 / 56 : 15;
        if (fade <= 0) continue;
        int xq = (k_note[i].x << 8) + 14 * e8, yq = (k_note[i].y << 8) - 72 * e8;
        s_splOld[n++] = spl_note(xq, yq, k_nw[k], k_nh[k], k_na[k], HEXC(k_nc[k]), fade);
    }
    int u = frame % 180;
    if (u > 90) u = 180 - u;
    int up = frame ? 3 * 256 * u * u / 8100 * (270 - 2 * u) / 90 : 0;
    s_splOld[n++] = spl_fruit(up);
    s_splOldN = n;
    if (!full)
        for (int i = 0; i < n; i++) ui_rows(&s_spl, s_splOld[i].y, s_splOld[i].y + s_splOld[i].h);

    int focus = !frame ? 2 : s_splFocus, bot = full || focus != s_splBotFocus;
    if (bot) {
        Surf *s = &g_bot;
        const Col bg = HEXC(SPL_BG_RGB), ln = HEXC(SPL_LINE_RGB);
        for (int y = 0; y < GH; y++) gfx_fill(s, 0, y, s->w, 1, (y & 3) == 0 ? ln : bg);
        const uint16_t *row = focus == 2 ? k_splRowLoading : focus ? k_splRowStart : k_splRowSettings;
        for (int y = 0; y < SPL_ROW_H; y++) memcpy(&s->px[(ROW_Y + y) * GW + ROW_X], &row[y * SPL_ROW_W], SPL_ROW_W * 2);
        s_splBotFocus = focus;
    }
    if (frame < 24) {
        int a16 = 16 - frame * 16 / 24;
        gfx_blend(&g_top, 0, 0, g_top.w, GH, HEXC(0xFFFFFF), a16);
        gfx_blend(&g_bot, 0, 0, g_bot.w, GH, HEXC(0xFFFFFF), a16);
        if (frame == 23) s_splBotFocus = -1;
    }
    return bot;
}
