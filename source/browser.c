#include "browser.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <ctype.h>
#include <strings.h>
#include <stdlib.h>

int browser_is_wav(const char *n)
{
    size_t l = strlen(n);
    if (l < 5) return 0;
    const char *e = n + l - 4;
    return e[0] == '.' && tolower((unsigned char)e[1]) == 'w' && tolower((unsigned char)e[2]) == 'a' && tolower((unsigned char)e[3]) == 'v';
}

static int ci_cmp(const char *a, const char *b)
{
    while (*a && *b) {
        int d = tolower((unsigned char)*a) - tolower((unsigned char)*b);
        if (d) return d;
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

static int entry_less(const BrEntry *a, const BrEntry *b)
{
    if (a->isDir != b->isDir) return a->isDir > b->isDir;
    return ci_cmp(a->name, b->name) < 0;
}

static int list_dir(Browser *b)
{
    DIR *d = opendir(b->dir);
    if (!d) return 0;
    b->count = 0;
    b->sel = 0;
    b->skipped = 0;

    if (strcmp(b->dir, b->root) != 0) {
        strcpy(b->e[0].name, "..");
        b->e[0].isDir = 2;
        b->count = 1;
    }

    struct dirent *de;
    char full[DSFL_PATH_MAX + BR_NAME + 2];
    while ((de = readdir(d)) != NULL) {
        const char *n = de->d_name;
        if (n[0] == '.') continue;
        if (strlen(n) >= BR_NAME || strlen(b->dir) + 1 + strlen(n) >= DSFL_PATH_MAX) {
            b->skipped++;
            continue;
        }
        snprintf(full, sizeof(full), "%s/%s", b->dir, n);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        int isDir = S_ISDIR(st.st_mode);
        if (!isDir && !browser_is_wav(n)) continue;
        if (b->count >= BR_MAX) {
            b->skipped++;
            continue;
        }
        BrEntry *e = &b->e[b->count++];
        strcpy(e->name, n);
        e->isDir = (uint8_t)isDir;
    }
    closedir(d);

    for (int i = 1; i < b->count; i++) {
        BrEntry t = b->e[i];
        int j = i - 1;
        while (j >= 0 && entry_less(&t, &b->e[j])) {
            b->e[j + 1] = b->e[j];
            j--;
        }
        b->e[j + 1] = t;
    }
    if (strcmp(b->dir, b->root) == 0 && b->nRecent) {
        int n = b->nRecent;
        if (b->count + n > BR_MAX) b->count = BR_MAX - n;
        memmove(&b->e[n], &b->e[0], b->count * sizeof(BrEntry));
        for (int i = 0; i < n; i++) {
            const char *bn = strrchr(b->recPath[i], '/');
            snprintf(b->e[i].name, BR_NAME, "%s", bn ? bn + 1 : b->recPath[i]);
            b->e[i].isDir = 3;
            b->e[i].rec = (uint8_t)i;
        }
        b->count += n;
    }
    return 1;
}

void browser_add_recent(Browser *b, const char *path)
{
    int n = b->nRecent, at = n < BR_RECENT ? n : BR_RECENT - 1;
    for (int i = 0; i < n; i++)
        if (!strcmp(b->recPath[i], path)) {
            at = i;
            break;
        }
    if (at == n && n < BR_RECENT) b->nRecent++;
    for (int i = at; i > 0; i--) memcpy(b->recPath[i], b->recPath[i - 1], DSFL_PATH_MAX);
    snprintf(b->recPath[0], DSFL_PATH_MAX, "%s", path);
}

int browser_open(Browser *b, const char *root, const char *startDir)
{
    snprintf(b->root, sizeof(b->root), "%s", root);
    snprintf(b->dir, sizeof(b->dir), "%s", startDir && startDir[0] ? startDir : root);
    if (strncmp(b->dir, b->root, strlen(b->root)) != 0) snprintf(b->dir, sizeof(b->dir), "%s", root);
    if (list_dir(b)) return 1;
    snprintf(b->dir, sizeof(b->dir), "%s", root);
    return list_dir(b);
}

void browser_up(Browser *b)
{
    if (strcmp(b->dir, b->root) == 0) return;
    char prev[BR_NAME];
    char *slash = strrchr(b->dir, '/');
    if (!slash) return;
    snprintf(prev, sizeof(prev), "%s", slash + 1);
    *slash = 0;
    if (strlen(b->dir) < strlen(b->root)) snprintf(b->dir, sizeof(b->dir), "%s", b->root);
    if (!list_dir(b)) {
        snprintf(b->dir, sizeof(b->dir), "%s", b->root);
        list_dir(b);
        return;
    }
    for (int i = 0; i < b->count; i++)
        if (strcmp(b->e[i].name, prev) == 0) {
            b->sel = i;
            break;
        }
}

void browser_move(Browser *b, int delta)
{
    if (b->count == 0) {
        b->sel = 0;
        return;
    }
    b->sel += delta;
    if (b->sel < 0) b->sel = 0;
    if (b->sel >= b->count) b->sel = b->count - 1;
}

int browser_activate(Browser *b, char *outPath, int outLen)
{
    if (b->count == 0) return 0;
    BrEntry *e = &b->e[b->sel];
    if (e->isDir == 2) {
        browser_up(b);
        return 0;
    }
    if (e->isDir == 3) {
        snprintf(outPath, outLen, "%s", b->recPath[e->rec]);
        return 1;
    }
    if (e->isDir) {
        char old[DSFL_PATH_MAX];
        snprintf(old, sizeof(old), "%s", b->dir);
        size_t l = strlen(b->dir);
        if (l + 1 + strlen(e->name) >= sizeof(b->dir)) return 0;
        b->dir[l] = '/';
        strcpy(b->dir + l + 1, e->name);
        if (!list_dir(b)) {
            snprintf(b->dir, sizeof(b->dir), "%s", old);
            list_dir(b);
        }
        return 0;
    }
    snprintf(outPath, outLen, "%s/%s", b->dir, e->name);
    return 1;
}

static int kit_txt(const char *dir, KitSound *out, int max)
{
    char p[DSFL_PATH_MAX + 16], line[200];
    snprintf(p, sizeof(p), "%s/kit.txt", dir);
    FILE *f = fopen(p, "r");
    if (!f) return -1;
    int n = 0;
    while (n < max && fgets(line, sizeof(line), f)) {
        if (line[0] == '#' || !strchr(line, '|')) continue;
        char fn[KIT_FILE] = "", nm[16] = "";
        if (sscanf(line, "%111[^|]|%15[^|\r\n]", fn, nm) < 2) continue;
        snprintf(out[n].file, KIT_FILE, "%s", fn);
        snprintf(out[n].name, DSFL_NAME_MAX, "%s", nm);
        n++;
    }
    fclose(f);
    return n;
}

static int has_word(const char *s, const char *w)
{
    size_t l = strlen(w);
    for (; *s; s++)
        if (!strncasecmp(s, w, l)) return 1;
    return 0;
}

enum { K_KICK, K_CLAP, K_HAT, K_SNARE, K_PERC, K_808, K_OPEN, K_OTHER };
static const char *k_kitNames[K_OTHER] = { "Kick", "Clap", "Hat", "Snare", "Perc", "808", "OpenHat" };

static int kit_kind(const char *rel)
{
    if (has_word(rel, "808") || has_word(rel, "bass")) return K_808;
    if (has_word(rel, "kick") || has_word(rel, "kik")) return K_KICK;
    if (has_word(rel, "snare") || has_word(rel, "snr")) return K_SNARE;
    if (has_word(rel, "clap") || has_word(rel, "clp")) return K_CLAP;
    if (has_word(rel, "open") || has_word(rel, "ohh") || has_word(rel, "oh_") || has_word(rel, "oh ")) return K_OPEN;
    if (has_word(rel, "hat") || has_word(rel, "hh") || has_word(rel, "hihat")) return K_HAT;
    if (has_word(rel, "perc") || has_word(rel, "rim") || has_word(rel, "shaker") || has_word(rel, "tom") || has_word(rel, "bell"))
        return K_PERC;
    return K_OTHER;
}

static void clean_name(const char *rel, char *out)
{
    const char *b = strrchr(rel, '/');
    b = b ? b + 1 : rel;
    while (*b && (isdigit((unsigned char)*b) || *b == ' ' || *b == '_' || *b == '-' || *b == '.')) b++;
    if (!*b) b = rel;
    int n = 0;
    for (; *b && n < DSFL_NAME_MAX - 1; b++) {
        if (*b == '.' && !strchr(b + 1, '.')) break;
        out[n++] = *b == '_' ? ' ' : *b;
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = 0;
}

static int rel_cmp(const void *a, const void *b) { return ci_cmp((const char *)a, (const char *)b); }

static int collect(const char *dir, const char *sub, KitPath *rel, int n, int max, int *subdirs)
{
    char path[DSFL_PATH_MAX + KIT_FILE + 2];
    size_t dl = strlen(dir), sl = strlen(sub);
    if (dl + sl + 2 > sizeof(path)) return n;
    memcpy(path, dir, dl + 1);
    if (sl) {
        path[dl] = '/';
        memcpy(path + dl + 1, sub, sl + 1);
    }
    DIR *d = opendir(path);
    if (!d) return n;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && n < max) {
        const char *nm = de->d_name;
        size_t nl = strlen(nm);
        if (nm[0] == '.' || sl + nl + 2 > KIT_FILE) continue;
        if (browser_is_wav(nm)) {
            if (!sl && !strcasecmp(nm, "demo.wav")) continue;
            char *r = rel[n++];
            if (sl) {
                memcpy(r, sub, sl);
                r[sl] = '/';
                memcpy(r + sl + 1, nm, nl + 1);
            } else memcpy(r, nm, nl + 1);
        } else if (!sl && subdirs && dl + nl + 2 <= sizeof(path)) {
            struct stat st;
            path[dl] = '/';
            memcpy(path + dl + 1, nm, nl + 1);
            if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) (*subdirs)++;
            path[dl] = 0;
        }
    }
    closedir(d);
    return n;
}

int kit_read(const char *dir, int autoScan, KitSound *out, int max)
{
    int n = kit_txt(dir, out, max);
    if (n >= 0 || !autoScan) return n < 0 ? 0 : n;

    enum { CAND = 96 };
    KitPath *rel = malloc(CAND * sizeof(KitPath));
    if (!rel) return 0;
    int subdirs = 0, c = collect(dir, "", rel, 0, CAND, &subdirs);
    int top = c;
    if (subdirs) {
        DIR *d = opendir(dir);
        struct dirent *de;
        while (d && (de = readdir(d)) != NULL && c < CAND) {
            if (de->d_name[0] == '.' || browser_is_wav(de->d_name)) continue;
            c = collect(dir, de->d_name, rel, c, CAND, NULL);
        }
        if (d) closedir(d);
    }
    if (!top && c && !strcmp(strrchr(dir, '/') ? strrchr(dir, '/') + 1 : dir, "kits")) c = 0;
    qsort(rel, (size_t)c, sizeof(KitPath), rel_cmp);

    const char *base = strrchr(dir, '/');
    int dirKind = kit_kind(base ? base + 1 : dir);
    uint8_t used[CAND] = { 0 }, kind[CAND];
    for (int i = 0; i < c; i++) {
        kind[i] = (uint8_t)kit_kind(rel[i]);
        if (kind[i] == K_OTHER) kind[i] = (uint8_t)dirKind;
    }
    n = 0;
    for (int k = 0; k < K_OTHER && n < max; k++)
        for (int i = 0; i < c; i++)
            if (!used[i] && kind[i] == k) {
                snprintf(out[n].file, KIT_FILE, "%s", rel[i]);
                snprintf(out[n].name, DSFL_NAME_MAX, "%s", k_kitNames[k]);
                used[i] = 1;
                n++;
                break;
            }
    static const char *k_short[K_OTHER] = { "Kick", "Clap", "Hat", "Snare", "Perc", "808", "OHat" };
    int count[K_OTHER] = { 0 };
    for (int i = 0; i < c && n < max; i++) {
        if (used[i]) continue;
        int k = kind[i];
        snprintf(out[n].file, KIT_FILE, "%s", rel[i]);
        if (k == K_OTHER) clean_name(rel[i], out[n].name);
        else snprintf(out[n].name, DSFL_NAME_MAX, "%s %d", k_short[k], 2 + count[k]++ % 8);
        n++;
    }
    free(rel);
    return n >= 2 ? n : 0;
}
