#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "browser.h"

static int fails;

static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static void touch(const char *dir, const char *name)
{
    char p[256];
    snprintf(p, sizeof(p), "%s/%s", dir, name);
    FILE *f = fopen(p, "wb");
    if (f) fclose(f);
}

static int find(const KitSound *k, int n, const char *name, const char *file)
{
    for (int i = 0; i < n; i++)
        if (!strcmp(k[i].name, name)) return !file || !strcmp(k[i].file, file);
    return 0;
}

int main(void)
{
    char root[] = "/tmp/kittestXXXXXX";
    if (!mkdtemp(root)) return 1;
    char kits[128], kit[160], sub[200];
    snprintf(kits, sizeof(kits), "%s/kits", root);
    snprintf(kit, sizeof(kit), "%s/My Pack", kits);
    mkdir(kits, 0777);
    mkdir(kit, 0777);
    touch(kit, "01 Kick Hard.wav");
    touch(kit, "808 Long.WAV");
    touch(kit, "clap_1.wav");
    touch(kit, "fx riser.wav");
    touch(kit, "demo.wav");
    touch(kit, "readme.txt");
    snprintf(sub, sizeof(sub), "%s/Snares", kit);
    mkdir(sub, 0777);
    touch(sub, "snr 2.wav");
    snprintf(sub, sizeof(sub), "%s/Hats", kit);
    mkdir(sub, 0777);
    touch(sub, "HH closed.wav");
    touch(sub, "Open hat.wav");

    KitSound k[KIT_MAX];
    int n = kit_read(kit, 1, k, KIT_MAX);
    check(n == 7, "a folder of WAVs is a kit without kit.txt (demo.wav left out)");
    check(!strcmp(k[0].name, "Kick") && !strcmp(k[1].name, "Clap") && !strcmp(k[2].name, "Hat") && !strcmp(k[3].name, "Snare"),
            "the first sounds line up with the default Kick, Clap, Hat, Snare channels");
    check(find(k, n, "Snare", "Snares/snr 2.wav"), "sounds in subfolders are found");
    check(find(k, n, "808", "808 Long.WAV"), "808 is picked out by name");
    check(find(k, n, "OpenHat", "Hats/Open hat.wav"), "open hats don't count as the closed hat");
    check(find(k, n, "fx rise", NULL), "other sounds keep a short version of their file name");
    check(kit_read(kit, 0, k, KIT_MAX) == 0, "without auto scan, a folder needs kit.txt");
    check(kit_read(kits, 1, k, KIT_MAX) == 0, "the kits folder itself isn't treated as one kit");
    check(kit_read(kit, 1, k, 3) == 3, "the count is capped");

    char only808[200];
    snprintf(only808, sizeof(only808), "%s/808s", kit);
    mkdir(only808, 0777);
    touch(only808, "DSL Drop.wav");
    touch(only808, "Overload.wav");
    n = kit_read(only808, 1, k, KIT_MAX);
    check(n == 2 && !strcmp(k[0].name, "808") && !strcmp(k[1].name, "808 2"), "a folder named 808s names its sounds 808, 808 2");
    snprintf(only808, sizeof(only808), "%s/FX", kit);
    mkdir(only808, 0777);
    touch(only808, "riser.wav");
    check(kit_read(only808, 1, k, KIT_MAX) == 0, "a folder with one sound isn't offered as a kit");

    char p[256];
    snprintf(p, sizeof(p), "%s/kit.txt", kit);
    FILE *f = fopen(p, "w");
    fprintf(f, "# my order\nfx riser.wav|Riser|0\n01 Kick Hard.wav|Kick|0\n");
    fclose(f);
    n = kit_read(kit, 1, k, KIT_MAX);
    check(n == 2 && !strcmp(k[0].name, "Riser") && !strcmp(k[1].file, "01 Kick Hard.wav"), "kit.txt still wins when it's there");

    char cmd[200];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
    if (system(cmd)) return 1;
    if (fails) return 1;
    printf("ALL KIT TESTS PASSED\n");
    return 0;
}
