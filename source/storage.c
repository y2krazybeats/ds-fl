#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "storage.h"

static char s_root[32];
static int s_ok;

int storage_ok(void) { return s_ok; }
const char *storage_root(void) { return s_root; }

void storage_path(char *out, int outLen, const char *sub) { snprintf(out, outLen, "%s/%s", s_root, sub); }

static int is_dir(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

int storage_init(void)
{
    s_ok = 0;
    if (!fatInitDefault()) return 0;

#ifdef DSFL_SIM
    static const char *roots[] = { "/tmp/simsd/dsfl" };
#elif defined(DSFL_3DS)
    static const char *roots[] = { "sdmc:/dsfl" };
#else
    static const char *roots[] = { "sd:/dsfl", "fat:/dsfl", "/dsfl" };
#endif
    for (unsigned i = 0; i < sizeof(roots) / sizeof(roots[0]); i++)
        if (is_dir(roots[i])) {
            strcpy(s_root, roots[i]);
            s_ok = 1;
            break;
        }

    if (!s_ok)
        for (unsigned i = 0; i < sizeof(roots) / sizeof(roots[0]); i++) {
            mkdir(roots[i], 0777);
            if (is_dir(roots[i])) {
                strcpy(s_root, roots[i]);
                s_ok = 1;
                break;
            }
        }
    if (!s_ok) return 0;

    static const char *subs[] = { "samples", "kit", "projects", "exports", "rompler", "bounces", "kits", "midi" };
    char p[64];
    for (unsigned i = 0; i < sizeof(subs) / sizeof(subs[0]); i++) {
        storage_path(p, sizeof(p), subs[i]);
        if (!is_dir(p)) mkdir(p, 0777);
    }
    return 1;
}
