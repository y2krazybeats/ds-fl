#include "chop.h"
#include <stdlib.h>

int chop_even(uint32_t frames, int n, uint32_t *out)
{
    if (n < 1) n = 1;
    for (int i = 0; i < n; i++) out[i] = (uint32_t)((uint64_t)frames * (uint32_t)i / (uint32_t)n);
    return n;
}

#define CHOP_WIN 256
#define CHOP_MAXW 4096

int chop_detect(const int16_t *d, uint32_t frames, uint32_t rate, int max, uint32_t *out)
{
    if (max < 1) return 0;
    out[0] = 0;
    if (!d || frames < CHOP_WIN * 4) return 1;
    uint32_t nw = frames / CHOP_WIN;
    if (nw > CHOP_MAXW) nw = CHOP_MAXW;
    uint32_t win = frames / nw;
    static uint32_t e[CHOP_MAXW];
    static int32_t flux[CHOP_MAXW];
    uint32_t peak = 1;
    for (uint32_t w = 0; w < nw; w++) {
        uint32_t s = 0;
        const int16_t *p = d + (uint64_t)w * win;
        for (uint32_t i = 0; i < win; i += 2) s += (uint32_t)abs(p[i]);
        e[w] = s / (win / 2);
        if (e[w] > peak) peak = e[w];
    }
    for (uint32_t w = 0; w < nw; w++) {
        uint32_t prev = w >= 2 ? (e[w - 1] + e[w - 2]) / 2 : (w ? e[w - 1] : 0);
        int32_t r = (int32_t)e[w] - (int32_t)(prev + prev / 2);
        flux[w] = (e[w] > peak / 12 && r > (int32_t)(peak / 16)) ? r : 0;
    }
    uint32_t gap = (uint32_t)((uint64_t)rate * 70 / 1000 / win);
    if (gap < 1) gap = 1;
    int n = 1;
    while (n < max) {
        int32_t best = 0;
        uint32_t bw = 0;
        for (uint32_t w = 1; w < nw; w++)
            if (flux[w] > best) {
                best = flux[w];
                bw = w;
            }
        if (best <= 0) break;
        for (uint32_t k = bw > gap ? bw - gap : 0; k < bw + gap && k < nw; k++) flux[k] = 0;
        uint32_t pos = bw * win;
        if (pos < gap * win) continue;
        out[n++] = pos;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && out[j] < out[j - 1]; j--) {
            uint32_t t = out[j];
            out[j] = out[j - 1];
            out[j - 1] = t;
        }
    for (int i = 1; i < n; i++) {
        uint32_t p = out[i], lo = p > win ? p - win : 0, bestp = p;
        int bestv = 1 << 20;
        for (uint32_t q = p; q > lo; q--) {
            int v = abs(d[q]);
            if (v < bestv) {
                bestv = v;
                bestp = q;
            }
            if (v < 64) break;
        }
        out[i] = bestp;
    }
    return n;
}

uint32_t chop_zero(const int16_t *d, uint32_t frames, uint32_t pos, uint32_t win)
{
    if (!d || frames < 2) return pos;
    if (pos >= frames) pos = frames - 1;
    if (pos == 0) return 0;
    for (uint32_t k = 0; k <= win; k++) {
        uint32_t a = pos >= k ? pos - k : 0, b = pos + k < frames ? pos + k : frames - 1;
        if (a > 0 && ((d[a - 1] < 0) != (d[a] < 0) || d[a] == 0)) return a;
        if (b > 0 && ((d[b - 1] < 0) != (d[b] < 0) || d[b] == 0)) return b;
    }
    return pos;
}

void chop_fade(int16_t *d, uint32_t n, uint32_t in, uint32_t out)
{
    if (in > n / 2) in = n / 2;
    if (out > n / 2) out = n / 2;
    for (uint32_t i = 0; i < in; i++) d[i] = (int16_t)((int32_t)d[i] * (int32_t)i / (int32_t)in);
    for (uint32_t i = 0; i < out; i++) d[n - 1 - i] = (int16_t)((int32_t)d[n - 1 - i] * (int32_t)i / (int32_t)out);
}

int chop_add(uint32_t *m, int n, int max, uint32_t pos)
{
    if (n >= max) return -1;
    int k = 0;
    while (k < n && m[k] < pos) k++;
    if (k < n && m[k] == pos) return -1;
    for (int i = n; i > k; i--) m[i] = m[i - 1];
    m[k] = pos;
    return k;
}
