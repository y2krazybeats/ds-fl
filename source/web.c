#include "web.h"
#include "midi.h"
#include "project.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <unistd.h>

#define MAXC 4
#define REQ_MAX 1536
#define CHUNK 4096

enum { B_NONE, B_MEM, B_FILE, B_ZIP };
#define ZIP_MAX 48

typedef struct {
    char name[96];
    char path[160];
    uint8_t *mem;
    uint32_t size, crc, off;
} ZipEnt;

typedef struct {
    ZipEnt e[ZIP_MAX];
    int n, cur, stage;
    FILE *f;
    uint32_t pos, done;
    uint8_t tmp[512];
    uint32_t tmpN, tmpAt;
} Zip;

typedef struct {
    int fd;
    char req[REQ_MAX];
    int reqN, state;
    char head[512];
    int headN, headAt;
    int kind;
    uint8_t *mem;
    uint32_t memN, memAt;
    FILE *f;
    uint32_t total, sent;
    Zip *zip;
    uint8_t buf[CHUNK];
    uint32_t bufN, bufAt;
    int idle;
    char what[48];
    FILE *up;
    uint32_t upLen, upGot;
    char upDst[320], upArea[12], upBank[24];
    uint8_t upMem[256];
} Conn;

static int s_lfd = -1;
static Conn s_c[MAXC];
static WebHooks s_h;
static char s_root[128], s_act[64] = "Waiting for your phone or laptop";
static int s_sending = -1, s_receiving = -1;

static uint32_t s_crcT[256];
static uint32_t crc32_up(uint32_t c, const uint8_t *d, uint32_t n)
{
    if (!s_crcT[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t k = i;
            for (int j = 0; j < 8; j++) k = (k >> 1) ^ (0xEDB88320u & (0u - (k & 1)));
            s_crcT[i] = k;
        }
    c = ~c;
    for (uint32_t i = 0; i < n; i++) c = s_crcT[(c ^ d[i]) & 255] ^ (c >> 8);
    return ~c;
}

static void act(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_act, sizeof(s_act), fmt, ap);
    va_end(ap);
}

static void busy(const char *what, int pct)
{
    if (s_h.busy) s_h.busy(s_h.user, what, pct);
}

static void safe_name(char *out, int n, const char *in, const char *fallback)
{
    int j = 0;
    for (int i = 0; in[i] && j < n - 1; i++) {
        char c = in[i];
        out[j++] = ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
                           ? c
                           : (c == ' ' ? '_' : '-');
    }
    out[j] = 0;
    if (!j) snprintf(out, (size_t)n, "%s", fallback);
}

static uint32_t file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (uint32_t)st.st_size : 0;
}

static uint32_t proj_crc(const Project *p)
{
    return crc32_up(0, (const uint8_t *)p, (uint32_t)((const uint8_t *)&p->notesIn - (const uint8_t *)p));
}

static void pw16(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
}
static void pw32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    b[2] = (uint8_t)(v >> 16);
    b[3] = (uint8_t)(v >> 24);
}

typedef struct {
    char *b;
    uint32_t n, cap;
} Txt;
static void tx(Txt *t, const char *fmt, ...)
{
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int l = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (l < 0) return;
    if (l >= (int)sizeof(tmp)) l = sizeof(tmp) - 1;
    if (t->n + (uint32_t)l + 1 > t->cap) {
        uint32_t nc = t->cap ? t->cap * 2 : 8192;
        while (nc < t->n + (uint32_t)l + 1) nc *= 2;
        char *b = (char *)realloc(t->b, nc);
        if (!b) return;
        t->b = b;
        t->cap = nc;
    }
    memcpy(t->b + t->n, tmp, (size_t)l);
    t->n += (uint32_t)l;
    t->b[t->n] = 0;
}
static void tx_raw(Txt *t, const char *s)
{
    while (*s) {
        char c[1001];
        int k = 0;
        while (*s && k < 1000) c[k++] = *s++;
        c[k] = 0;
        tx(t, "%s", c);
    }
}

static uint32_t s_mixCrc, s_stemCrc[DSFL_CHANNELS];

static int render_cached(const Project *p, int solo, const char *path, uint32_t *key, char *err, int errLen)
{
    uint32_t k = proj_crc(p) ^ (uint32_t)(solo + 2) * 0x9E3779B1u;
    if (*key == k && file_size(path) > 44) return 1;
    if (!s_h.render || !s_h.render(s_h.user, p, solo, path, err, errLen)) return 0;
    *key = k;
    return 1;
}

static void beat_name(const Project *p, char *out, int n) { safe_name(out, n, p->name, "DS-FL_beat"); }

static void stem_name(const Project *p, int c, char *out, int n)
{
    char nm[24];
    safe_name(nm, sizeof(nm), p->ch[c].name, "channel");
    snprintf(out, (size_t)n, "%02d_%s.wav", c + 1, nm);
}

#include "web_page_data.h"

static void js_str(Txt *t, const char *s)
{
    tx(t, "\"");
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') tx(t, "\\%c", c);
        else if (c == '<') tx(t, "\\u003c");
        else if (c < 32) tx(t, "\\u%04x", c);
        else tx(t, "%c", c);
    }
    tx(t, "\"");
}

static char *build_page(const Project *p, uint32_t *len, int rate)
{
    Txt t = { NULL, 0, 0 };
    int bars = engine_song_bars(p), song = bars > 0;
    if (!song) bars = engine_pattern_bars(p, p->curPat);
    int bpm = p->bpm ? p->bpm : 140;
    uint32_t secs = (uint32_t)bars * 4u * 60u / (uint32_t)bpm;
    uint8_t used[DSFL_CHANNELS];
    int nst = midi_active(p, used);
    uint32_t wavB = (secs + (song ? 2u * 4u * 60u / (uint32_t)bpm : 0u)) * (uint32_t)rate * 4u;
    tx_raw(&t, k_page_a);
    tx(&t, "{\"name\":");
    js_str(&t, p->name[0] ? p->name : "My beat");
    tx(&t, ",\"bpm\":%d,\"bars\":%d,\"secs\":%lu,\"stems\":%d,\"song\":%d,\"wav\":%lu,\"skin\":%d,\"ch\":%d,\"exports\":[", bpm, bars,
            (unsigned long)secs, nst, song, (unsigned long)wavB, s_h.skin, p->numChannels);
    char dir[200];
    snprintf(dir, sizeof(dir), "%s/exports", s_root);
    DIR *d = opendir(dir);
    int listed = 0;
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL && listed < 60) {
            const char *n = de->d_name, *dot = strrchr(n, '.');
            if (n[0] == '.' || !dot || (strcasecmp(dot, ".wav") && strcasecmp(dot, ".png"))) continue;
            char fp[480];
            snprintf(fp, sizeof(fp), "%s/%s", dir, n);
            tx(&t, "%s[", listed ? "," : "");
            js_str(&t, n);
            tx(&t, ",%lu]", (unsigned long)file_size(fp));
            listed++;
        }
        closedir(d);
    }
    tx(&t, "]}");
    tx_raw(&t, k_page_b);
    tx_raw(&t, k_page_font);
    tx_raw(&t, k_page_c);
    *len = t.n;
    return t.b;
}

static void conn_free(Conn *c)
{
    if (c->fd >= 0) close(c->fd);
    if (c->f) fclose(c->f);
    if (c->up) {
        char t[336];
        fclose(c->up);
        snprintf(t, sizeof(t), "%s.part", c->upDst);
        remove(t);
    }
    if (c->zip) {
        if (c->zip->f) fclose(c->zip->f);
        for (int i = 0; i < c->zip->n; i++) free(c->zip->e[i].mem);
        free(c->zip);
    }
    free(c->mem);
    memset(c, 0, sizeof(*c));
    c->fd = -1;
}

static void respond(Conn *c, int code, const char *type, uint32_t len, const char *fname)
{
    const char *msg = code == 200 ? "OK" : code == 404 ? "Not Found" : code == 500 ? "Internal Server Error" : "Bad Request";
    char disp[160] = "";
    if (fname) snprintf(disp, sizeof(disp), "Content-Disposition: attachment; filename=\"%s\"\r\n", fname);
    c->headN = snprintf(c->head, sizeof(c->head),
            "HTTP/1.0 %d %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\n%sAccept-Ranges: bytes\r\nCache-Control: no-store\r\nConnection: "
            "close\r\n\r\n",
            code, msg, type, (unsigned long)len, disp);
    c->headAt = 0;
    c->total = len;
    c->sent = 0;
    c->state = 1;
}

static void respond_text(Conn *c, int code, const char *text)
{
    c->kind = B_MEM;
    c->memN = (uint32_t)strlen(text);
    c->mem = (uint8_t *)malloc(c->memN + 1);
    if (c->mem) memcpy(c->mem, text, c->memN + 1);
    else c->memN = 0;
    respond(c, code, "text/plain; charset=utf-8", c->memN, NULL);
}

static void respond_mem(Conn *c, uint8_t *mem, uint32_t n, const char *type, const char *fname)
{
    c->kind = B_MEM;
    c->mem = mem;
    c->memN = n;
    c->memAt = 0;
    respond(c, 200, type, n, fname);
}

static int respond_file(Conn *c, const char *path, const char *type, const char *fname)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    c->kind = B_FILE;
    c->f = f;
    uint32_t size = file_size(path);
    const char *rg = strstr(c->req, "Range: bytes=");
    if (!rg) rg = strstr(c->req, "range: bytes=");
    unsigned long r0 = 0, r1 = 0;
    int nr = rg ? sscanf(rg + 13, "%lu-%lu", &r0, &r1) : 0;
    if (nr >= 1 && size && r0 < size) {
        if (nr < 2 || r1 >= size) r1 = size - 1;
        if (r1 < r0) r1 = r0;
        fseek(f, (long)r0, SEEK_SET);
        uint32_t n = (uint32_t)(r1 - r0 + 1);
        c->headN = snprintf(c->head, sizeof(c->head),
                "HTTP/1.0 206 Partial Content\r\nContent-Type: %s\r\nContent-Length: %lu\r\nContent-Range: bytes "
                "%lu-%lu/%lu\r\nAccept-Ranges: bytes\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                type, (unsigned long)n, r0, r1, (unsigned long)size);
        c->headAt = 0;
        c->total = n;
        c->sent = 0;
        c->state = 1;
        return 1;
    }
    respond(c, 200, type, size, fname);
    return 1;
}

static void zip_add(Zip *z, const char *name, const char *path, uint8_t *mem, uint32_t size)
{
    if (z->n >= ZIP_MAX) {
        free(mem);
        return;
    }
    ZipEnt *e = &z->e[z->n++];
    memset(e, 0, sizeof(*e));
    snprintf(e->name, sizeof(e->name), "%s", name);
    if (path) snprintf(e->path, sizeof(e->path), "%s", path);
    e->mem = mem;
    e->size = path ? file_size(path) : size;
}

static uint32_t zip_total(const Zip *z)
{
    uint32_t t = 22;
    for (int i = 0; i < z->n; i++) {
        uint32_t nl = (uint32_t)strlen(z->e[i].name);
        t += 30 + nl + z->e[i].size + 16 + 46 + nl;
    }
    return t;
}

static uint32_t zip_fill(Conn *c)
{
    Zip *z = c->zip;
    uint8_t *b = c->buf;
    for (;;) {
        if (z->stage == 4) return 0;
        if (z->stage == 3) {
            if (z->cur < z->n) {
                ZipEnt *e = &z->e[z->cur++];
                uint32_t nl = (uint32_t)strlen(e->name);
                memset(b, 0, 46);
                pw32(b, 0x02014b50);
                pw16(b + 4, 20);
                pw16(b + 6, 20);
                pw16(b + 8, 8);
                pw32(b + 16, e->crc);
                pw32(b + 20, e->size);
                pw32(b + 24, e->size);
                pw16(b + 28, nl);
                pw32(b + 42, e->off);
                memcpy(b + 46, e->name, nl);
                return 46 + nl;
            }
            uint32_t cd = 0, cdStart = 0;
            for (int i = 0; i < z->n; i++) {
                uint32_t nl = (uint32_t)strlen(z->e[i].name);
                cd += 46 + nl;
            }
            cdStart = z->pos;
            for (int i = 0; i < z->n; i++) {
                uint32_t nl = (uint32_t)strlen(z->e[i].name);
                cdStart -= 46 + nl;
            }
            (void)cdStart;
            memset(b, 0, 22);
            pw32(b, 0x06054b50);
            pw16(b + 8, (uint32_t)z->n);
            pw16(b + 10, (uint32_t)z->n);
            pw32(b + 12, cd);
            pw32(b + 16, z->done);
            z->stage = 4;
            return 22;
        }
        if (z->cur >= z->n) {
            z->done = z->pos;
            z->stage = 3;
            z->cur = 0;
            continue;
        }
        ZipEnt *e = &z->e[z->cur];
        if (z->stage == 0) {
            uint32_t nl = (uint32_t)strlen(e->name);
            e->off = z->pos;
            memset(b, 0, 30);
            pw32(b, 0x04034b50);
            pw16(b + 4, 20);
            pw16(b + 6, 8);
            pw16(b + 26, nl);
            memcpy(b + 30, e->name, nl);
            z->stage = 1;
            e->crc = 0;
            if (e->path[0]) { z->f = fopen(e->path, "rb"); }
            z->pos += 30 + nl;
            act("Sending %.40s", e->name);
            return 30 + nl;
        }
        if (z->stage == 1) {
            uint32_t got = 0;
            if (e->mem) {
                uint32_t left = e->size - (z->tmpAt);
                got = left > CHUNK ? CHUNK : left;
                memcpy(b, e->mem + z->tmpAt, got);
                z->tmpAt += got;
            } else if (z->f) {
                uint32_t left = e->size - z->tmpAt;
                uint32_t want = left > CHUNK ? CHUNK : left;
                got = want ? (uint32_t)fread(b, 1, want, z->f) : 0;
                if (got < want) memset(b + got, 0, want - got), got = want;
                z->tmpAt += got;
            } else {
                uint32_t left = e->size - z->tmpAt;
                got = left > CHUNK ? CHUNK : left;
                memset(b, 0, got);
                z->tmpAt += got;
            }
            if (got) {
                e->crc = crc32_up(e->crc, b, got);
                z->pos += got;
                return got;
            }
            if (z->f) {
                fclose(z->f);
                z->f = NULL;
            }
            z->stage = 2;
            continue;
        }
        pw32(b, 0x08074b50);
        pw32(b + 4, e->crc);
        pw32(b + 8, e->size);
        pw32(b + 12, e->size);
        z->pos += 16;
        z->tmpAt = 0;
        z->stage = 0;
        z->cur++;
        return 16;
    }
}

static void url_decode(char *s)
{
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && s[1] && s[2]) {
            char h[3] = { s[1], s[2], 0 };
            *o++ = (char)strtol(h, NULL, 16);
            s += 2;
        } else if (*s == '+') *o++ = ' ';
        else *o++ = *s;
    }
    *o = 0;
}

static void serve_zip(Conn *c, const Project *p, int stems, int all)
{
    char err[48] = "", path[200], base[32], name[96];
    beat_name(p, base, sizeof(base));
    Zip *z = (Zip *)calloc(1, sizeof(Zip));
    if (!z) {
        respond_text(c, 500, "The DS is out of memory");
        return;
    }
    if (all) {
        snprintf(path, sizeof(path), "%s/web/mix.wav", s_root);
        busy("Rendering the mix", 0);
        if (!render_cached(p, -1, path, &s_mixCrc, err, sizeof(err))) {
            free(z);
            respond_text(c, 500, err);
            return;
        }
        snprintf(name, sizeof(name), "%s/%s_mix.wav", base, base);
        zip_add(z, name, path, NULL, 0);
        uint32_t ml;
        uint8_t *m = midi_export(p, -1, &ml);
        if (m) {
            snprintf(name, sizeof(name), "%s/%s.mid", base, base);
            zip_add(z, name, NULL, m, ml);
        }
        int pats[DSFL_PATTERNS], np = midi_patterns(p, pats, DSFL_PATTERNS);
        for (int i = 0; i < np; i++) {
            m = midi_export(p, pats[i], &ml);
            char pn[24];
            safe_name(pn, sizeof(pn), p->pat[pats[i]].name, "pattern");
            if (m) {
                snprintf(name, sizeof(name), "%s/patterns/%02d_%s.mid", base, pats[i] + 1, pn);
                zip_add(z, name, NULL, m, ml);
            }
        }
    }
    if (stems || all) {
        uint8_t used[DSFL_CHANNELS];
        int n = midi_active(p, used), k = 0;
        for (int ch = 0; ch < DSFL_CHANNELS; ch++) {
            if (!used[ch]) continue;
            char sn[48];
            stem_name(p, ch, sn, sizeof(sn));
            snprintf(path, sizeof(path), "%s/web/stem_%02d.wav", s_root, ch);
            char what[64];
            snprintf(what, sizeof(what), "Stem %d of %d: %.20s", ++k, n, p->ch[ch].name);
            busy(what, k * 100 / (n ? n : 1));
            if (!render_cached(p, ch, path, &s_stemCrc[ch], err, sizeof(err))) {
                for (int i = 0; i < z->n; i++) free(z->e[i].mem);
                free(z);
                respond_text(c, 500, err);
                return;
            }
            snprintf(name, sizeof(name), "%s/stems/%s", base, sn);
            zip_add(z, name, path, NULL, 0);
        }
    }
    c->kind = B_ZIP;
    c->zip = z;
    snprintf(name, sizeof(name), "%s_%s.zip", base, all ? "everything" : "stems");
    respond(c, 200, "application/zip", zip_total(z), name);
    snprintf(c->what, sizeof(c->what), "%.40s", name);
}

static int safe_seg(const char *s)
{
    size_t n = strlen(s);
    if (!n || n > 40 || s[0] == '.' || s[0] == ' ') return 0;
    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (!(ch >= 'a' && ch <= 'z') && !(ch >= 'A' && ch <= 'Z') && !(ch >= '0' && ch <= '9') && !strchr(" -_.()&'+,!#", ch)) return 0;
    }
    return 1;
}
static int has_ext(const char *n, const char *e1, const char *e2)
{
    const char *d = strrchr(n, '.');
    return d && (!strcasecmp(d, e1) || (e2 && !strcasecmp(d, e2)));
}
static uint32_t content_length(const char *req)
{
    for (const char *h = req; (h = strchr(h, '\n')) != NULL;) {
        h++;
        if (!strncasecmp(h, "Content-Length:", 15)) return (uint32_t)strtoul(h + 15, NULL, 10);
    }
    return 0xFFFFFFFFu;
}
static int builtin_bank(const char *b) { return !strcmp(b, "General MIDI"); }

static void bank_add_line(Conn *c)
{
    char path[220], line[160], fo[64];
    c->upMem[c->upGot < sizeof(c->upMem) ? c->upGot : sizeof(c->upMem) - 1] = 0;
    if (sscanf((const char *)c->upMem, "%159[^\r\n]", line) != 1 || sscanf(line, "%63[^|]|", fo) != 1 || !safe_seg(fo)) {
        respond_text(c, 400, "Bad bank line");
        return;
    }
    snprintf(path, sizeof(path), "%s/rompler/%s/bank.txt", s_root, c->upBank);
    static char old[16384];
    size_t on = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        on = fread(old, 1, sizeof(old) - 1, f);
        fclose(f);
    }
    old[on] = 0;
    f = fopen(path, "w");
    if (!f) {
        respond_text(c, 500, "Can't write to the SD card");
        return;
    }
    if (!on) fprintf(f, "# DS-FL bank: %s (from the Wi-Fi page)\n# folder|group|attack|decay|sustain|release|tone\n", c->upBank);
    size_t fl = strlen(fo);
    for (char *l = old; *l;) {
        char *e = strchr(l, '\n');
        size_t ll = e ? (size_t)(e - l) : strlen(l);
        if (!(ll > fl && !strncmp(l, fo, fl) && l[fl] == '|')) fprintf(f, "%.*s\n", (int)ll, l);
        l += ll + (e ? 1 : 0);
    }
    fprintf(f, "%s\n", line);
    fclose(f);
    respond_text(c, 200, "OK");
    act("Got %.30s", fo);
    if (s_h.got) s_h.got(s_h.user, "bankline", path);
}

static void upload_done(Conn *c)
{
    if (!strcmp(c->upArea, "bankline")) {
        bank_add_line(c);
        return;
    }
    char t[336];
    fclose(c->up);
    c->up = NULL;
    snprintf(t, sizeof(t), "%s.part", c->upDst);
    if (!strcmp(c->upArea, "project")) {
        char mg[4] = { 0 };
        FILE *f = fopen(t, "rb");
        int ok = f && fread(mg, 1, 4, f) == 4 && !memcmp(mg, "DSFL", 4);
        if (f) fclose(f);
        if (!ok) {
            remove(t);
            respond_text(c, 400, "That's not a DS-FL project");
            return;
        }
    }
    remove(c->upDst);
    if (rename(t, c->upDst)) {
        remove(t);
        respond_text(c, 500, "Can't write to the SD card");
        return;
    }
    const char *n = strrchr(c->upDst, '/');
    act("Got %.36s", n ? n + 1 : c->upDst);
    respond_text(c, 200, "OK");
    if (s_h.got) s_h.got(s_h.user, c->upArea, c->upDst);
}

static void begin_upload(Conn *c, char *url)
{
    char *hend = strstr(c->req, "\r\n\r\n");
    uint32_t len = content_length(c->req);
    if (!hend || len == 0xFFFFFFFFu) {
        respond_text(c, 400, "Need a Content-Length");
        return;
    }
    char *body = hend + 4;
    uint32_t have = (uint32_t)(c->reqN - (int)(body - c->req));
    char *q = strchr(url, '?');
    if (q) *q = 0;
    url_decode(url);
    char *seg[5];
    int ns = 0;
    for (char *s = url + 1; ns < 5 && s && *s;) {
        seg[ns++] = s;
        s = strchr(s, '/');
        if (s) *s++ = 0;
    }
    for (int i = 1; i < ns; i++)
        if (!safe_seg(seg[i])) {
            respond_text(c, 400, "That file name won't work on the DS");
            return;
        }
    for (int i = 1; i < ns; i++)
        if (strlen(seg[i]) > 96) {
            respond_text(c, 400, "That file name is too long for the DS");
            return;
        }
    char dir[200];
    uint32_t maxLen = 0;
    if (ns == 3 && !strcmp(seg[1], "midi") && has_ext(seg[2], ".mid", ".midi")) {
        snprintf(dir, sizeof(dir), "%s/midi", s_root);
        maxLen = 1u << 20;
        snprintf(c->upDst, sizeof(c->upDst), "%s/%s", dir, seg[2]);
    } else if (ns == 3 && !strcmp(seg[1], "samples") && has_ext(seg[2], ".wav", NULL)) {
        snprintf(dir, sizeof(dir), "%s/samples", s_root);
        maxLen = 32u << 20;
        snprintf(c->upDst, sizeof(c->upDst), "%s/%s", dir, seg[2]);
    } else if (ns == 5 && !strcmp(seg[1], "bank") && !builtin_bank(seg[2]) && strlen(seg[2]) < 20 && strlen(seg[3]) < 24 &&
               (!strcmp(seg[4], "zones.txt") || (seg[4][0] == 'z' && has_ext(seg[4], ".wav", NULL)))) {
        snprintf(dir, sizeof(dir), "%s/rompler", s_root);
        mkdir(dir, 0777);
        snprintf(dir, sizeof(dir), "%s/rompler/%s", s_root, seg[2]);
        mkdir(dir, 0777);
        snprintf(dir, sizeof(dir), "%s/rompler/%s/%s", s_root, seg[2], seg[3]);
        maxLen = 8u << 20;
        snprintf(c->upDst, sizeof(c->upDst), "%s/%s", dir, seg[4]);
    } else if (ns == 3 && !strcmp(seg[1], "bankline") && !builtin_bank(seg[2]) && strlen(seg[2]) < 20) {
        snprintf(dir, sizeof(dir), "%s/rompler", s_root);
        mkdir(dir, 0777);
        snprintf(dir, sizeof(dir), "%s/rompler/%s", s_root, seg[2]);
        maxLen = sizeof(c->upMem) - 1;
        snprintf(c->upBank, sizeof(c->upBank), "%s", seg[2]);
    } else if (ns == 3 && !strcmp(seg[1], "project") && has_ext(seg[2], ".dsfl", NULL)) {
        snprintf(dir, sizeof(dir), "%s/projects", s_root);
        maxLen = PROJECT_MAX_SIZE;
        char stem[48];
        snprintf(stem, sizeof(stem), "%.*s", (int)(strlen(seg[2]) - 5), seg[2]);
        FILE *ex = NULL;
        for (int k = 1; k < 100; k++) {
            if (k == 1) snprintf(c->upDst, sizeof(c->upDst), "%s/%s.dsfl", dir, stem);
            else snprintf(c->upDst, sizeof(c->upDst), "%s/%.40s %d.dsfl", dir, stem, k);
            if (k == 1 && !strcasecmp(stem, "autosave")) continue;
            if (!(ex = fopen(c->upDst, "rb"))) break;
            fclose(ex);
        }
    } else {
        respond_text(c, 404, "The DS takes .mid, .wav, .mp3, .m4a, .sf2 and .dsfl");
        return;
    }
    if (len > maxLen) {
        respond_text(c, 400, "Too big for the DS");
        return;
    }
    mkdir(dir, 0777);
    snprintf(c->upArea, sizeof(c->upArea), "%s", seg[1]);
    c->upLen = len;
    c->upGot = 0;
    snprintf(c->what, sizeof(c->what), "%.40s", ns ? seg[ns - 1] : "file");
    if (!strcmp(c->upArea, "bankline")) {
        uint32_t n = have < len ? have : len;
        memcpy(c->upMem, body, n);
        c->upGot = n;
    } else {
        char t[336];
        snprintf(t, sizeof(t), "%s.part", c->upDst);
        c->up = fopen(t, "wb");
        if (!c->up) {
            respond_text(c, 500, "Can't write to the SD card");
            return;
        }
        uint32_t n = have < len ? have : len;
        if (n && fwrite(body, 1, n, c->up) != n) {
            fclose(c->up);
            c->up = NULL;
            remove(t);
            respond_text(c, 500, "The SD card is full");
            return;
        }
        c->upGot = n;
    }
    c->state = 2;
    if (c->upGot >= c->upLen) upload_done(c);
}

static void handle(Conn *c, const Project *p)
{
    char method[8] = "", url[300] = "";
    if (sscanf(c->req, "%7s %299s", method, url) == 2 && (!strcmp(method, "PUT") || !strcmp(method, "POST")) &&
            !strncmp(url, "/upload/", 8)) {
        begin_upload(c, url);
        return;
    }
    if (sscanf(c->req, "%7s %299s", method, url) != 2 || strcmp(method, "GET")) {
        respond_text(c, 400, "Only GET here");
        return;
    }
    char *q = strchr(url, '?');
    if (q) *q = 0;
    url_decode(url);
    char base[32], name[96], path[480], err[48] = "";
    beat_name(p, base, sizeof(base));
    snprintf(c->what, sizeof(c->what), "%.40s", url);

    if (!strcmp(url, "/") || !strcmp(url, "/index.html")) {
        uint32_t n;
        char *h = build_page(p, &n, s_h.rate ? s_h.rate : 32000);
        if (!h) {
            respond_text(c, 500, "The DS is out of memory");
            return;
        }
        respond_mem(c, (uint8_t *)h, n, "text/html; charset=utf-8", NULL);
        act("A browser opened the page");
        return;
    }
    if (!strcmp(url, "/card.png")) {
        snprintf(path, sizeof(path), "%s/web/card.png", s_root);
        if (!s_h.card || !s_h.card(s_h.user, path) || !respond_file(c, path, "image/png", NULL)) respond_text(c, 404, "No card");
        return;
    }
    if (!strcmp(url, "/mix.wav")) {
        snprintf(path, sizeof(path), "%s/web/mix.wav", s_root);
        busy("Rendering the mix", 0);
        if (!render_cached(p, -1, path, &s_mixCrc, err, sizeof(err))) {
            respond_text(c, 500, err[0] ? err : "Couldn't render");
            return;
        }
        snprintf(name, sizeof(name), "%s_mix.wav", base);
        if (!respond_file(c, path, "audio/wav", name)) respond_text(c, 500, "Couldn't open the mix");
        snprintf(c->what, sizeof(c->what), "%.40s", name);
        return;
    }
    if (!strcmp(url, "/beat.mid")) {
        uint32_t n;
        uint8_t *m = midi_export(p, -1, &n);
        if (!m) {
            respond_text(c, 404, "Nothing to export yet: add some steps or notes");
            return;
        }
        snprintf(name, sizeof(name), "%s.mid", base);
        respond_mem(c, m, n, "audio/midi", name);
        snprintf(c->what, sizeof(c->what), "%.40s", name);
        return;
    }
    if (!strcmp(url, "/project.dsfl")) {
        uint8_t *b = (uint8_t *)malloc(PROJECT_MAX_SIZE);
        uint32_t n = b ? project_serialize(p, b, PROJECT_MAX_SIZE) : 0;
        if (!n) {
            free(b);
            respond_text(c, 500, "Couldn't pack the project");
            return;
        }
        snprintf(name, sizeof(name), "%s.dsfl", base);
        respond_mem(c, b, n, "application/octet-stream", name);
        snprintf(c->what, sizeof(c->what), "%.40s", name);
        return;
    }
    if (!strcmp(url, "/stems.zip")) {
        serve_zip(c, p, 1, 0);
        return;
    }
    if (!strcmp(url, "/everything.zip")) {
        serve_zip(c, p, 1, 1);
        return;
    }
    if (!strncmp(url, "/exports/", 9)) {
        const char *fn = url + 9;
        if (!fn[0] || strchr(fn, '/') || strchr(fn, '\\') || strstr(fn, "..")) {
            respond_text(c, 404, "No such file");
            return;
        }
        snprintf(path, sizeof(path), "%s/exports/%s", s_root, fn);
        const char *dot = strrchr(fn, '.');
        const char *type = dot && !strcasecmp(dot, ".png")   ? "image/png"
                           : dot && !strcasecmp(dot, ".wav") ? "audio/wav"
                                                             : "application/octet-stream";
        if (!respond_file(c, path, type, fn)) respond_text(c, 404, "No such file");
        snprintf(c->what, sizeof(c->what), "%.40s", fn);
        return;
    }
    respond_text(c, 404, "Not here");
}

int web_start(int port, const char *root, const WebHooks *h, char *err, int errLen)
{
    if (s_lfd >= 0) return 1;
    for (int i = 0; i < MAXC; i++) {
        memset(&s_c[i], 0, sizeof(s_c[i]));
        s_c[i].fd = -1;
    }
    s_h = *h;
    snprintf(s_root, sizeof(s_root), "%s", root);
    char d[200];
    snprintf(d, sizeof(d), "%s/web", s_root);
    mkdir(d, 0777);
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        snprintf(err, (size_t)errLen, "No network socket");
        return 0;
    }
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (char *)&one, sizeof(one));
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&a, sizeof(a)) < 0 || listen(fd, 4) < 0) {
        close(fd);
        snprintf(err, (size_t)errLen, "Port %d is busy", port);
        return 0;
    }
    ioctl(fd, FIONBIO, (char *)&one);
    s_lfd = fd;
    s_sending = -1;
    act("Waiting for your phone or laptop");
    return 1;
}

void web_stop(void)
{
    for (int i = 0; i < MAXC; i++)
        if (s_c[i].fd >= 0) conn_free(&s_c[i]);
    if (s_lfd >= 0) close(s_lfd);
    s_lfd = -1;
    s_sending = -1;
}

int web_running(void) { return s_lfd >= 0; }
const char *web_activity(void) { return s_act; }
int web_sending(void) { return s_sending; }

static int would_block(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS; }

static uint32_t body_fill(Conn *c)
{
    if (c->kind == B_MEM) {
        uint32_t left = c->memN - c->memAt, n = left > CHUNK ? CHUNK : left;
        memcpy(c->buf, c->mem + c->memAt, n);
        c->memAt += n;
        return n;
    }
    if (c->kind == B_FILE) {
        uint32_t left = c->total - c->sent, n = left > CHUNK ? CHUNK : left;
        return n ? (uint32_t)fread(c->buf, 1, n, c->f) : 0;
    }
    if (c->kind == B_ZIP) return zip_fill(c);
    return 0;
}

void web_poll(const Project *p)
{
    if (s_lfd < 0) return;
    for (;;) {
        int slot = -1;
        for (int i = 0; i < MAXC; i++)
            if (s_c[i].fd < 0) {
                slot = i;
                break;
            }
        if (slot < 0) break;
        struct sockaddr_in a;
        socklen_t al = sizeof(a);
        int fd = accept(s_lfd, (struct sockaddr *)&a, &al);
        if (fd < 0) break;
        int one = 1;
        ioctl(fd, FIONBIO, (char *)&one);
        Conn *c = &s_c[slot];
        memset(c, 0, sizeof(*c));
        c->fd = fd;
    }
    int anySend = -1, anyRecv = -1;
    for (int i = 0; i < MAXC; i++) {
        Conn *c = &s_c[i];
        if (c->fd < 0) continue;
        if (c->state == 2) {
            int budget = 16 * 1024, progress = 0;
            while (budget > 0 && c->upGot < c->upLen) {
                uint32_t want = c->upLen - c->upGot;
                if (want > CHUNK) want = CHUNK;
                uint8_t *dst = !strcmp(c->upArea, "bankline") ? c->upMem + c->upGot : c->buf;
                int n = (int)recv(c->fd, dst, want, 0);
                if (n == 0 || (n < 0 && !would_block())) {
                    conn_free(c);
                    goto next;
                }
                if (n < 0) break;
                if (c->up && fwrite(c->buf, 1, (size_t)n, c->up) != (size_t)n) {
                    char t[336];
                    fclose(c->up);
                    c->up = NULL;
                    snprintf(t, sizeof(t), "%s.part", c->upDst);
                    remove(t);
                    respond_text(c, 500, "The SD card is full");
                    goto next;
                }
                c->upGot += (uint32_t)n;
                budget -= n;
                progress = 1;
            }
            if (c->upGot >= c->upLen) {
                upload_done(c);
                goto next;
            }
            if (progress) c->idle = 0;
            else if (++c->idle > 60 * 30) {
                conn_free(c);
                continue;
            }
            if (c->upLen > 64 * 1024) {
                int pct = (int)((uint64_t)c->upGot * 100 / c->upLen);
                anyRecv = pct;
                act("Receiving %.28s  %d%%", c->what, pct);
            }
            continue;
        }
        if (c->state == 0) {
            int n = (int)recv(c->fd, c->req + c->reqN, (size_t)(REQ_MAX - 1 - c->reqN), 0);
            if (n == 0 || (n < 0 && !would_block())) {
                conn_free(c);
                continue;
            }
            if (n > 0) {
                c->reqN += n;
                c->req[c->reqN] = 0;
                c->idle = 0;
            } else if (++c->idle > 60 * 20) {
                conn_free(c);
                continue;
            }
            if (strstr(c->req, "\r\n\r\n") || strstr(c->req, "\n\n") || c->reqN >= REQ_MAX - 1) {
                handle(c, p);
                c->idle = 0;
            }
            continue;
        }
        int budget = 16 * 1024, progress = 0;
        while (budget > 0) {
            if (c->headAt < c->headN) {
                int n = (int)send(c->fd, c->head + c->headAt, (size_t)(c->headN - c->headAt), 0);
                if (n < 0) {
                    if (would_block()) break;
                    conn_free(c);
                    goto next;
                }
                c->headAt += n;
                budget -= n;
                progress = 1;
                continue;
            }
            if (c->bufAt >= c->bufN) {
                c->bufAt = 0;
                c->bufN = body_fill(c);
                if (!c->bufN) {
                    if (c->total > 4096) act("Sent %.40s", c->what);
                    shutdown(c->fd, SHUT_WR);
                    conn_free(c);
                    goto next;
                }
            }
            int n = (int)send(c->fd, c->buf + c->bufAt, c->bufN - c->bufAt, 0);
            if (n < 0) {
                if (would_block()) break;
                conn_free(c);
                goto next;
            }
            c->bufAt += (uint32_t)n;
            c->sent += (uint32_t)n;
            budget -= n;
            progress = 1;
        }
        if (progress) c->idle = 0;
        else if (++c->idle > 60 * 60) {
            conn_free(c);
            continue;
        }
        if (c->total > 64 * 1024) {
            int pct = (int)((uint64_t)c->sent * 100 / c->total);
            anySend = pct;
            act("Sending %.30s  %d%%", c->what, pct);
        }
    next:;
    }
    s_sending = anySend;
    s_receiving = anyRecv;
}

int web_receiving(void) { return s_receiving; }
