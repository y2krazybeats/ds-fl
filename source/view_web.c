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
    gfx_fill(s, 0, 0, GW, GH, C_DESK);
    gfx_grad(s, 0, 0, GW, TITLE_H - 1, C_TITLE_TOP, C_TITLE_BOT);
    gfx_hline(s, 0, TITLE_H - 1, GW, C_BORDER);
    ui_fruit(s, 1, 1);
    gfx_text(s, F_BODY, 16, 1, "Wi-Fi page", C_TEXT);
    int st = net_state();
    if (st == NET_READY && web_running()) {
        char u[48];
        url(u, sizeof(u));
        if (strcmp(u, s_qrFor)) {
            qr_encode(&s_qr, u);
            snprintf(s_qrFor, sizeof(s_qrFor), "%s", u);
        }
        int n = s_qr.size, quiet = 4, px = (n + 8) * 4 <= 140 ? 4 : (n + 8) * 3 <= 140 ? 3 : 2;
        int side = (n + quiet * 2) * px, x0 = 6, y0 = TITLE_H + (GH - TITLE_H - side) / 2;
        gfx_fill(s, x0, y0, side, side, RAW(0xFFFFFF));
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                if (qr_dark(&s_qr, x, y)) gfx_fill(s, x0 + (x + quiet) * px, y0 + (y + quiet) * px, px, px, RAW(0x101010));
        int tx = x0 + side + 9, tw = GW - tx - 4;
        gfx_text_fit(s, F_SMALL, tx, 34, tw, "On your laptop or phone,", C_TEXT);
        gfx_text_fit(s, F_SMALL, tx, 45, tw, "open this address:", C_TEXT);
        gfx_round(s, tx - 4, 60, tw + 6, 34, HEXC(0x2A3236));
        gfx_text_fit(s, F_SMALL, tx, 62, tw, "http://", C_TEXT);
        gfx_text_fit(s, F_BODY, tx, 74, tw, net_addr(), C_ACCENT);
        gfx_text_fit(s, F_SMALL, tx, 104, tw, "Same Wi-Fi as the DS.", C_TEXT);
        gfx_text_fit(s, F_SMALL, tx, 122, tw, "Or point your phone's", C_TEXT);
        gfx_text_fit(s, F_SMALL, tx, 133, tw, "camera at the code.", C_TEXT);
        return;
    }
    if (st == NET_FAILED) {
        gfx_text_c(s, F_BODY, 0, GW, 46, "Couldn't join the Wi-Fi", C_REC);
        char t[48];
        snprintf(t, sizeof(t), "Stopped at: %s", net_detail());
        gfx_text_c(s, F_SMALL, 0, GW, 66, t, C_TEXT_DIM);
        static const char *l[4] = { "Check the network is saved in the DSi's", "System Settings > Internet (the one ftpd",
            "uses) and that you're in range.", "Tap Try again on the touch screen." };
        for (int i = 0; i < 4; i++) gfx_text_c(s, F_SMALL, 0, GW, 90 + i * 12, l[i], C_TEXT);
        return;
    }
    if (st == NET_READY && web_start_error()[0]) {
        gfx_text_c(s, F_BODY, 0, GW, 56, "Wi-Fi is on, the page isn't", C_REC);
        char t[64];
        snprintf(t, sizeof(t), "%s - trying again", web_start_error());
        gfx_text_c(s, F_SMALL, 0, GW, 78, t, C_TEXT_DIM);
        gfx_text_c(s, F_SMALL, 0, GW, 100, "If it doesn't clear: Done, then open the", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, GW, 112, "Wi-Fi page again (or restart DS-FL).", C_TEXT);
        return;
    }
    static const char *dots[4] = { "", ".", "..", "..." };
    char t[32];
    snprintf(t, sizeof(t), "Joining Wi-Fi%s", dots[(a->frameNo / 20) & 3]);
    gfx_text_c(s, F_BODY, 0, GW, 70, t, C_ACCENT);
    gfx_text_c(s, F_SMALL, 0, GW, 94, "using the network saved on your DSi", C_TEXT_DIM);
    gfx_text_c(s, F_SMALL, 0, GW, 108, net_detail(), C_TEXT_DIM);
}

static void link_art(Surf *s, int frame, int dir)
{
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
    gfx_fill(s, 0, 0, GW, DOCK_Y, C_WIN);
    gfx_grad(s, 0, 0, GW, TITLE_H - 1, C_TITLE_TOP, C_TITLE_BOT);
    gfx_hline(s, 0, TITLE_H - 1, GW, C_BORDER);
    ui_fruit(s, 1, 1);
    gfx_text(s, F_BODY, 16, 1, "Wi-Fi", C_TEXT);
    ui_close(s, GW - 7, 8);

    int st = net_state(), sending = web_sending(), receiving = web_receiving();
    const char *head = st == NET_READY ? "Wi-Fi is on" : st == NET_FAILED ? "No Wi-Fi" : "Connecting";
    int hw = gfx_text_w(F_TITLE, head);
    gfx_text_big(s, F_TITLE, (GW - hw) / 2, 20, head, 1, C_TEXT, C_TEXT, HEXC(0x101416), -1000);
    link_art(s, a->frameNo, receiving >= 0 ? 1 : -1);

    if (st == NET_FAILED) {
        gfx_text_c(s, F_SMALL, 0, GW, 92, "Couldn't join your Wi-Fi.", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, GW, 104, "Is the DSi close enough to the router?", C_TEXT);
    } else if (st != NET_READY) {
        gfx_text_c(s, F_SMALL, 0, GW, 96, "Joining the Wi-Fi network", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, GW, 108, "saved on your DSi", C_TEXT);
    } else {
        gfx_text_c(s, F_SMALL, 0, GW, 90, "Scan the code up top, or open the link,", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, GW, 102, "to grab WAVs, stems and MIDIs, or send", C_TEXT);
        gfx_text_c(s, F_SMALL, 0, GW, 114, "MIDIs, samples and SoundFonts to your DS.", C_TEXT);
    }

    Col dot = st == NET_READY ? C_GREEN : st == NET_FAILED ? C_REC : HEXC(0xE0C341);
    const char *msg = st == NET_READY ? web_activity() : st == NET_FAILED ? "Not connected" : "Joining your Wi-Fi...";
    gfx_round(s, 12, 130, GW - 24, 16, C_DESK);
    gfx_disc(s, 21, 138, 3, dot);
    gfx_text_fit(s, F_SMALL, 29, 132, GW - 48, msg, C_TEXT);
    int pct = sending >= 0 ? sending : receiving;
    if (pct >= 0) {
        gfx_fill(s, 14, 143, GW - 28, 2, HEXC(0x161B1D));
        gfx_fill(s, 14, 143, (GW - 28) * pct / 100, 2, C_ACCENT);
    }

    if (st == NET_FAILED) {
        ui_button(s, 44, 154, 80, 15, "Try again (A)", 1);
        ui_button(s, 132, 154, 80, 15, "Close (B)", 0);
    } else ui_button(s, 68, 154, 120, 15, "Done (B)", 1);
}

int web_touch(App *a, Input *in)
{
    (void)a;
    int failed = net_state() == NET_FAILED;
    if (in->down & (KEY_B | KEY_START)) return 1;
    if (in->down & KEY_A) return failed ? 2 : 1;
    if (!in->tdown && !in->tup) return 0;
    if (in->ty < TITLE_H && in->tx >= GW - 24) return 1;
    if (in->ty >= 150 && in->ty < 174) {
        if (failed) return in->tx >= 40 && in->tx < 126 ? 2 : in->tx >= 128 && in->tx < 216 ? 1 : 0;
        if (in->tx >= 64 && in->tx < 192) return 1;
    }
    return 0;
}
