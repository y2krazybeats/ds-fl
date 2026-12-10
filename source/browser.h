#ifndef DSFL_BROWSER_H
#define DSFL_BROWSER_H

#include "engine.h"

#define BR_MAX 256
#define BR_NAME 96

typedef struct {
    char name[BR_NAME];
    uint8_t isDir;
    uint8_t rec;
} BrEntry;
#define BR_RECENT 5

typedef struct {
    char root[DSFL_PATH_MAX];
    char dir[DSFL_PATH_MAX];
    BrEntry e[BR_MAX];
    int count;
    int sel;
    int skipped;
    char recPath[BR_RECENT][DSFL_PATH_MAX];
    int nRecent;
} Browser;

int browser_open(Browser *b, const char *root, const char *startDir);
int browser_activate(Browser *b, char *outPath, int outLen);
void browser_up(Browser *b);
void browser_move(Browser *b, int delta);
int browser_is_wav(const char *name);
void browser_add_recent(Browser *b, const char *path);

#define KIT_MAX 32
#define KIT_FILE 112

typedef char KitPath[KIT_FILE];

typedef struct {
    char file[KIT_FILE];
    char name[DSFL_NAME_MAX];
} KitSound;

int kit_read(const char *dir, int autoScan, KitSound *out, int max);

#endif
