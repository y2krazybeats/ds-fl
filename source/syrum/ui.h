#ifndef SYRUM_UI_H
#define SYRUM_UI_H

#include "gfx.h"
#include "synth.h"

enum {
    K_A = 1,
    K_B = 2,
    K_SELECT = 4,
    K_START = 8,
    K_RIGHT = 16,
    K_LEFT = 32,
    K_UP = 64,
    K_DOWN = 128,
    K_R = 256,
    K_L = 512,
    K_X = 1024,
    K_Y = 2048
};

typedef struct {
    int down, held;
    int touch, tx, ty;
} SyrInput;

typedef struct {
    int n;
    int16_t y0[8], y1[8];
} SyrBands;
extern Surf g_top, g_bot;
extern SyrBands g_syrDirty[2];

void syrum_ui_init(void);
void syrum_ui_open(void);
void syrum_ui_close(void);
void syrum_ui_toast(const char *t);
void syrum_ui_frame(const SyrInput *in);

int syrum_host_load_user(SyrPatch *slots, int n);
int syrum_host_save_user(const SyrPatch *slots, int n);
int syrum_host_cpu(void);
void syrum_host_edited(int id);
void syrum_host_swap(int on);
int syrum_host_drops(void);

typedef struct {
    int16_t x, y, w, h;
    uint8_t type, screen;
    const char *what;
} SyrRect;
int syrum_ui_rects(SyrRect *out, int max);
#endif
