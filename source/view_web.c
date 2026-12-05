#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "views.h"
#include "ui.h"
#include "net.h"
#include "qr.h"
#include "web.h"

#define RAW(h) ((Col)(HEXC(h) & 0x7FFF))

static QrCode s_qr;
static char s_qrFor[48];

static void url(char *b, int n) { snprintf(b, (size_t)n, "http://%s/", net_addr()); }

void web_top(App *a, Surf *s)
{
    (void)a;
    int tb = (TITLE_H - 16) / 2;
    gfx_fill(s, 0, 0, s->w, s->h, C_DESK);
    gfx_grad(s, 0, 0, s->w, TITLE_H - 1, C_TITLE_TOP, C_TITLE_BOT);
    gfx_hline(s, 0, TITLE_H - 1, s->w, C_BORDER);
    ui_fruit(s, 1, tb + 1);
    gfx_text(s, F_BODY, 16, tb + 1, "Wi-Fi page", C_TEXT);
    int st = net_state();
    if (st == NET_READY && web_running()) {
        char u[48];
        url(u, sizeof(u));
        if (strcmp(u, s_qrFor)) {
            qr_encode(&s_qr, u);
            snprintf(s_qrFor, sizeof(s_qrFor), "%s", u);
        }
        int n = s_qr.size, quiet = 4, px = (n + 8) * 4 <= SY(140) ? 4 : (n + 8) * 3 <= SY(140) ? 3 : 2;
        int side = (n + quiet * 2) * px, x0 = TX(6), y0 = TITLE_H + (s->h - TITLE_H - side) / 2;
        gfx_fill(s, x0, y0, side, side, RAW(0xFFFFFF));
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                if (qr_dark(&s_qr, x, y)) gfx_fill(s, x0 + (x + quiet) * px, y0 + (y + quiet) * px, px, px, RAW(0x101010));
        int tx = x0 + side + 9, tw = s->w - tx - 4;
        gfx_text_fit(s, F_SMALL, tx, SY(34), tw, "On your laptop or phone,", C_TEXT);
        gfx_text_fit(s, F_SMALL, tx, SY(45), tw, "open this address:", C_TEXT);
        gfx_round(s, tx - 4, SY(60), tw + 6, SY(74) + 20 - SY(60), HEXC(0x2A3236));
        gfx_text_fit(s, F_SMALL, tx, SY(62), tw, "http://", C_TEXT);
        gfx_text_fit(s, F_BODY, tx, SY(74), tw, net_addr(), C_ACCENT);
        gfx_text_fit(s, F_SMALL, tx, SY(104), tw, "Same Wi-Fi as the DS.", C_TEXT);
        gfx_text_fit(s, F_SMALL, tx, SY(122), tw, "Or point your phone's", C_TEXT);
        gfx_text_fit(s, F_SMALL, tx, SY(133), tw, "camera at the code.", C_TEXT);
        return;
    }
    if (st == NET_FAILED) {
        gfx_text_c(s, F_BODY, 0, s->w, SY(46), "Couldn't join the Wi-Fi", C_REC);
        char t[48];
        snprintf(t, sizeof(t), "Stopped at: %s", net_detail());
        gfx_text_c(s, F_SMALL, 0, s->w, SY(66), t, C_TEXT_DIM);
        static const char *l[4] = { "Check the network is saved in the DSi's", "System Settings > Internet (the one ftpd",
            "uses) and that you're in range.", "Tap Try again on the touch screen." };
        for (int i = 0; i < 4; i++) gfx_text_c(s, F_SMALL, 0, s->w, SY(90) + i * 12, l[i], C_TEXT);
        return;
    }
    if (st == NET_READY && web_start_error()[0]) {
        gfx_text_c(s, F_BODY, 0, s->w, SY(56), "Wi-Fi is on, the page isn't", C_REC);
        char t[64];
        snprintf(t, sizeof(t), "%s - trying again", web_start_error());
        gfx_text_c(s, F_SMALL, 0, s->w, SY(78), t, C_TEXT_DIM);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(100), "If it doesn't clear: Done, then open the", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(112), "Wi-Fi page again (or restart DS-FL).", C_TEXT);
        return;
    }
    static const char *dots[4] = { "", ".", "..", "..." };
    char t[32];
    snprintf(t, sizeof(t), "Joining Wi-Fi%s", dots[(a->frameNo / 20) & 3]);
    gfx_text_c(s, F_BODY, 0, s->w, SY(70), t, C_ACCENT);
    gfx_text_c(s, F_SMALL, 0, s->w, SY(94), "using the network saved on your DSi", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 0, s->w, SY(108), net_detail(), C_TEXT_DIM);
}

static void link_art(Surf *s0, int frame, int dir)
{
    // a 256x192 picture: centred on wider screens, kept at its height band
    Surf sub, *s = s0;
    if (s0->w != 256 || GH != 192) {
        sub = gfx_sub(s0, (s0->w - 256) / 2, SY(52) - 52, 256, 192);
        s = &sub;
    }
    gfx_round(s, 52, 52, 40, 26, C_HILITE);
    gfx_fill(s, 55, 55, 34, 20, C_BORDER);
    gfx_fill(s, 58, 58, 18, 3, C_ACCENT);
    gfx_fill(s, 58, 63, 26, 2, C_TEXT_DIM);
    gfx_fill(s, 58, 67, 22, 2, C_TEXT_DIM);
    gfx_round(s, 46, 78, 52, 5, HEXC(0x7D868C));
    gfx_round(s, 168, 48, 32, 18, C_ACCENT_DIM);
    gfx_fill(s, 172, 51, 24, 12, C_BORDER);
    gfx_disc(s, 177, 55, 2, C_ACCENT);
    gfx_round(s, 168, 67, 32, 18, C_ACCENT_DIM);
    gfx_fill(s, 176, 70, 16, 12, C_BORDER);
    gfx_fill(s, 179, 73, 10, 2, C_GREEN);
    for (int i = 0; i < 5; i++) {
        int x = 110 + i * 11, lit = ((frame / 6) % 5) == (dir > 0 ? i : 4 - i);
        gfx_disc(s, x, 66, lit ? 3 : 2, lit ? C_ACCENT : HEXC(0x7D868C));
    }
}

void web_bot(App *a, Surf *s)
{
    int tb = (TITLE_H - 16) / 2;
    gfx_fill(s, 0, 0, s->w, DOCK_Y, C_WIN);
    gfx_grad(s, 0, 0, s->w, TITLE_H - 1, C_TITLE_TOP, C_TITLE_BOT);
    gfx_hline(s, 0, TITLE_H - 1, s->w, C_BORDER);
    ui_fruit(s, 1, tb + 1);
    gfx_text(s, F_BODY, 16, tb + 1, "Wi-Fi", C_TEXT);
    ui_close(s, s->w - 7, TITLE_H / 2);

    int st = net_state(), sending = web_sending(), receiving = web_receiving();
    const char *head = st == NET_READY ? "You're online!" : st == NET_FAILED ? "No Wi-Fi..." : "Connecting...";
    int hw = gfx_text_w(F_TITLE, head);
    gfx_text_big(s, F_TITLE, (s->w - hw) / 2, SY(20), head, 1, HEXC(0xFFD46A), HEXC(0xF07A1A), HEXC(0x101416), -100);
    link_art(s, a->frameNo, receiving >= 0 ? 1 : -1);

    if (st == NET_FAILED) {
        gfx_text_c(s, F_SMALL, 0, s->w, SY(92), "Couldn't join your Wi-Fi.", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(104), "Same network as ftpd? In range?", C_TEXT);
    } else if (st != NET_READY) {
        gfx_text_c(s, F_SMALL, 0, s->w, SY(96), "Hang tight: joining the Wi-Fi", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(108), "saved on your DSi...", C_TEXT);
    } else {
        gfx_text_c(s, F_SMALL, 0, s->w, SY(90), "Scan the code up top, or open the link,", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(102), "to grab WAVs, stems and MIDIs, or send", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, s->w, SY(114), "MIDIs, samples and SoundFonts to your DS.", C_TEXT);
    }

    Col dot = st == NET_READY ? C_GREEN : st == NET_FAILED ? C_REC : HEXC(0xE0C341);
    const char *msg = st == NET_READY ? web_activity() : st == NET_FAILED ? "Not connected" : "Joining your Wi-Fi...";
    int sy = SY(130);
    gfx_round(s, 12, sy, s->w - 24, 16, C_DESK);
    gfx_disc(s, 21, sy + 8, 3, dot);
    gfx_text_fit(s, F_SMALL, 29, sy + 2, s->w - 48, msg, C_TEXT);
    int pct = sending >= 0 ? sending : receiving;
    if (pct >= 0) {
        gfx_fill(s, 14, sy + 13, s->w - 28, 2, HEXC(0x161B1D));
        gfx_fill(s, 14, sy + 13, (s->w - 28) * pct / 100, 2, C_ACCENT);
    }

    if (st == NET_FAILED) {
        ui_button(s, SX(44), SY(154), SX(80), 15, "Try again (A)", 1);
        ui_button(s, SX(132), SY(154), SX(80), 15, "Close (B)", 0);
    } else ui_button(s, SX(68), SY(154), SX(120), 15, "Done (B)", 1);
}

int web_touch(App *a, Input *in)
{
    (void)a;
    int failed = net_state() == NET_FAILED;
    if (in->down & (KEY_B | KEY_START)) return 1;
    if (in->down & KEY_A) return failed ? 2 : 1;
    if (!in->tdown && !in->tup) return 0;
    if (in->ty < TITLE_H && in->tx >= LW - 24) return 1;
    if (in->ty >= SY(154) - 4 && in->ty < DOCK_Y) {
        int x = in->tx;
        if (failed) return x >= SX(40) && x < SX(126) ? 2 : x >= SX(128) && x < SX(216) ? 1 : 0;
        if (x >= SX(64) && x < SX(192)) return 1;
    }
    return 0;
}
