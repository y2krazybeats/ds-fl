// 3DS version of source/ui_ds.c: push the two software surfaces to the 3DS screens.
#include <3ds.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "skin.h"

extern int g_dsfl_main_on_top; // set by lcdMainOnTop/lcdMainOnBottom (nds3ds.c)
static int s_shownOnTop = -1;

// Native layout (DSFL_WIDE): g_top is 400x240 for the top screen, g_bot 320x240 for the bottom one,
// copied 1:1. Syrum's screen swap shows g_bot (then 400 wide) on the top screen and the middle
// 320 columns of g_top (where Syrum lays out its overview) on the bottom one.
#define SWAP_OX ((TW - BW) / 2)

void ui_init(void)
{
    gfxInitDefault();
    atexit(gfxExit);
    gfxSetScreenFormat(GFX_TOP, GSP_RGB5_A1_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB5_A1_OES);
    // ponytail: single buffer so dirty bands stay valid; may tear, switch to double + full copy if it shows.
    gfxSetDoubleBuffering(GFX_TOP, false);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    u16 w, h;
    memset(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h), 0, w * h * 2);
    memset(gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h), 0, w * h * 2);
}

// The 3DS framebuffer is stored rotated: column x holds 240 pixels, bottom to top.
// Copies rows [y0, y1) of columns [sx, sx + w) of s to screen column ox onwards.
static void copy_rows(const Surf *s, int sx, int w, gfxScreen_t scr, int ox, int y0, int y1)
{
    if (y0 < 0) y0 = 0;
    if (y1 > GH) y1 = GH;
    if (y1 <= y0) return;
    static u16 themed[GW * GH];
    const u16 *src = s->px;
    if (skin_apply(src + y0 * GW, themed + y0 * GW, (y1 - y0) * GW)) src = themed;
    u16 *fb = (u16 *)gfxGetFramebuffer(scr, GFX_LEFT, NULL, NULL);
    for (int x = 0; x < w; x++) {
        u16 *col = fb + (x + ox) * 240 + 239;
        const u16 *p = src + sx + x;
        for (int y = y0; y < y1; y++) {
            u16 c = p[y * GW]; // DS BGR555: r low bits
            col[-y] = (u16)((c & 31) << 11 | ((c >> 5) & 31) << 6 | ((c >> 10) & 31) << 1 | 1);
        }
    }
}

void ui_present(int bot, int top)
{
    int y0[2], y1[2];
    // Syrum's editor swaps screens. The DS just flips the LCDs; here both pictures move.
    int onTop = g_dsfl_main_on_top, full = onTop != s_shownOnTop;
    s_shownOnTop = onTop;
    if (full) {
        u16 w, h;
        memset(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &w, &h), 0, w * h * 2);
    }
    if (bot || full) {
        int n = ui_take_bands(0, y0, y1);
        if (full) n = 1, y0[0] = 0, y1[0] = GH;
        for (int i = 0; i < n; i++) copy_rows(&g_bot, 0, g_bot.w, onTop ? GFX_TOP : GFX_BOTTOM, 0, y0[i], y1[i]);
    }
    if (top || full) {
        int n = ui_take_bands(1, y0, y1);
        if (full) n = 1, y0[0] = 0, y1[0] = GH;
        for (int i = 0; i < n; i++)
            if (onTop) copy_rows(&g_top, SWAP_OX, BW, GFX_BOTTOM, 0, y0[i], y1[i]);
            else copy_rows(&g_top, 0, TW, GFX_TOP, 0, y0[i], y1[i]);
    }
    gfxFlushBuffers();
    gfxSwapBuffers();
}
