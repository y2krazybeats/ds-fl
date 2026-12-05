#ifndef DSFL_GFX_H
#define DSFL_GFX_H

#include <stdint.h>
#include "font_data.h"

// GW is the row stride of every surface buffer and GH their height. BW/TW are the
// layout widths of the bottom and top screens. DSFL_WIDE = 3DS screens (320x240, 400x240).
#ifdef DSFL_WIDE
#define GW 400
#define GH 240
#define BW 320
#define TW 400
#else
#define GW 256
#define GH 192
#define BW 256
#define TW 256
#endif

typedef uint16_t Col;
#define RGBC(r, g, b) ((Col)((((r) >> 3) & 31) | ((((g) >> 3) & 31) << 5) | ((((b) >> 3) & 31) << 10) | 0x8000))
#define HEXC(h) RGBC(((h) >> 16) & 255, ((h) >> 8) & 255, (h) & 255)

typedef struct {
    Col *px; // row stride GW
    int w, h;
} Surf;
// A w x h window of s at (x, y): layouts drawn into it are offset and clipped to it.
static inline Surf gfx_sub(const Surf *s, int x, int y, int w, int h) { return (Surf){ s->px + y * GW + x, w, h }; }

extern const FFont *F_SMALL, *F_BODY, *F_TITLE;

void gfx_fill(Surf *s, int x, int y, int w, int h, Col c);
void gfx_rect(Surf *s, int x, int y, int w, int h, Col c);
void gfx_hline(Surf *s, int x, int y, int w, Col c);
void gfx_vline(Surf *s, int x, int y, int h, Col c);
void gfx_round(Surf *s, int x, int y, int w, int h, Col c);
void gfx_round_rect(Surf *s, int x, int y, int w, int h, Col c);
void gfx_grad(Surf *s, int x, int y, int w, int h, Col top, Col bot);
void gfx_blend(Surf *s, int x, int y, int w, int h, Col c, int a16);
void gfx_pixel_blend(Surf *s, int x, int y, Col c, int a16);
Col gfx_mix(Col a, Col b, int a16);

void gfx_set_text_map(Col (*map)(Col));
int gfx_tiny(Surf *s, int x, int y, const char *t, Col c);
void gfx_set_crisp(int on);
int gfx_text(Surf *s, const FFont *f, int x, int y, const char *t, Col c);
int gfx_text_w(const FFont *f, const char *t);
void gfx_text_c(Surf *s, const FFont *f, int x, int w, int y, const char *t, Col c);
void gfx_text_ink(const FFont *f, const char *t, int *l, int *r);
void gfx_text_r(Surf *s, const FFont *f, int xr, int y, const char *t, Col c);
int gfx_text_fit(Surf *s, const FFont *f, int x, int y, int maxw, const char *t, Col c);

void gfx_disc(Surf *s, int cx, int cy, int r, Col c);
void gfx_ring(Surf *s, int cx, int cy, int r, Col c);
void gfx_line(Surf *s, int x0, int y0, int x1, int y1, Col c);
void gfx_tri(Surf *s, int x, int y, int w, int h, int dir, Col c);

void gfx_knob(Surf *s, int cx, int cy, int r, int val, int min, int max, int bipolar, int focus);
void gfx_led(Surf *s, int cx, int cy, int on, Col onCol);
int gfx_text_big(Surf *s, const FFont *f, int x, int y, const char *t, int scale, Col top, Col bot, Col outline, int shine);
void gfx_meter(Surf *s, int x, int y, int w, int h, int pct);

#endif
