#include "net.h"
#include <stdio.h>
#include <string.h>

#if defined(DSFL_3DS)
// The 3DS system joins Wi-Fi itself (WPA2 included): we only need the socket service.
#include <3ds.h>
#include <malloc.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

static int s_state = NET_OFF, s_wait, s_soc;
static char s_addr[20];
static u32 *s_socBuf;
void swiWaitForVBlank(void);

void net_begin(void)
{
    s_addr[0] = 0;
    s_wait = 0;
    if (!s_socBuf) s_socBuf = memalign(0x1000, 0x100000);
    if (!s_soc) s_soc = s_socBuf && R_SUCCEEDED(socInit(s_socBuf, 0x100000));
    s_state = s_soc ? NET_JOINING : NET_FAILED;
}

int net_state(void) { return s_state; }

void net_poll(void)
{
    if (s_state != NET_JOINING) return;
    struct in_addr ip = { .s_addr = (in_addr_t)gethostid() };
    if (ip.s_addr) {
        snprintf(s_addr, sizeof(s_addr), "%s", inet_ntoa(ip));
        s_state = NET_READY;
    } else if (++s_wait > 60 * 20) s_state = NET_FAILED;
}

const char *net_addr(void) { return s_addr; }
const char *net_detail(void) { return "waiting for the console's Wi-Fi"; }

void net_end(void)
{
    if (s_soc) socExit();
    s_soc = 0;
    s_state = NET_OFF;
}

void net_vblank(void) { swiWaitForVBlank(); }

#elif !defined(DSFL_SIM)
#include <nds.h>
#include <dswifi9.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static int s_state = NET_OFF, s_wait, s_last;
static char s_addr[20];

void net_begin(void)
{
    s_addr[0] = 0;
    s_wait = 0;
    s_last = -1;
    if (!Wifi_CheckInit()) {
        if (!Wifi_InitDefault(INIT_ONLY | WIFI_ATTEMPT_DSI_MODE)) {
            s_state = NET_FAILED;
            return;
        }
    } else {
        Wifi_EnableWifi();
        Wifi_DisconnectAP();
    }
    Wifi_AutoConnect();
    s_state = NET_JOINING;
}

int net_state(void) { return s_state; }

void net_poll(void)
{
    if (s_state != NET_JOINING) return;
    int st = Wifi_AssocStatus();
    s_last = st;
    if (st == ASSOCSTATUS_CANNOTCONNECT) {
        s_state = NET_FAILED;
        return;
    }
    if (st == ASSOCSTATUS_ASSOCIATED) {
        struct in_addr gw, mask, d1, d2;
        struct in_addr ip = Wifi_GetIPInfo(&gw, &mask, &d1, &d2);
        if (ip.s_addr) {
            snprintf(s_addr, sizeof(s_addr), "%s", inet_ntoa(ip));
            s_state = NET_READY;
        }
    }
    if (s_state == NET_JOINING && ++s_wait > 60 * 40) s_state = NET_FAILED;
}

const char *net_addr(void) { return s_addr; }

const char *net_detail(void)
{
    switch (s_last) {
    case ASSOCSTATUS_SEARCHING: return "searching for your network";
    case ASSOCSTATUS_AUTHENTICATING: return "checking the password";
    case ASSOCSTATUS_ASSOCIATING: return "joining";
    case ASSOCSTATUS_ACQUIRINGDHCP: return "getting an address";
    case ASSOCSTATUS_ASSOCIATED: return "joined, waiting for an address";
    case ASSOCSTATUS_CANNOTCONNECT: return "the network said no";
    default: return "starting the radio";
    }
}

void net_end(void)
{
    if (Wifi_CheckInit()) {
        Wifi_DisconnectAP();
        Wifi_DisableWifi();
    }
    s_state = NET_OFF;
}

void net_vblank(void) { cothread_yield_irq(IRQ_VBLANK); }

#else
#include <nds.h>
static int s_state = NET_OFF, s_t;
void net_begin(void)
{
    s_state = NET_JOINING;
    s_t = 0;
}
int net_state(void) { return s_state; }
void net_poll(void)
{
    if (s_state == NET_JOINING && ++s_t > 20) s_state = NET_READY;
}
const char *net_addr(void) { return "127.0.0.1"; }
void net_end(void) { s_state = NET_OFF; }
const char *net_detail(void) { return "joining"; }
void net_vblank(void) { swiWaitForVBlank(); }
#endif
