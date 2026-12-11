#ifndef DSFL_APP_H
#define DSFL_APP_H

#include <stdint.h>
#include "engine.h"
#include "browser.h"
#include "mixer.h"

typedef enum { VIEW_PLAYLIST = 0, VIEW_RACK, VIEW_PIANO, VIEW_MIXER, VIEW_BROWSER, VIEW_PADS, VIEW_COUNT } View;

#include "param_ids.h"

#define MAX_VIEW_PARAMS 16

typedef struct {
    int down, held, rep;
    int touching, tdown, tup;
    int tx, ty;
    int startX, startY;
    int frames;
} Input;

typedef struct {
    Project proj;
    Transport tr;
    View view;
    int sel;
    int param;
    int brush;
    char status[64];
    int statusTimer;
    uint8_t flash[DSFL_CHANNELS];
    uint8_t seenTrig[DSFL_CHANNELS];
    int cpu, clipLed;
    uint16_t peaks[MIX_TRACKS][2];
    int dirtyBot, dirtyTop;
    int dirtyBar;
    int headDirty;
    int touchHeld;
    uint32_t frameNo;
    int prTapNote;
    uint32_t prTapFrame;

    int rackScroll;
    int rackPage;
    int graphMode;
    int fxEdit;
    int stepEd, stepCh, stepIdx;
    uint16_t rackCells[8];
    uint8_t rackBtns;
    int rackHead;
    int rackHeadDrawn;
    uint8_t rackVols;
    uint16_t mixStrips;
    int mixMeters;

    int prLowKey;
    int prPage;
    int prSnap;
    int prLastLen;
    int prSel;
    int prTool;
    uint8_t prMark[DSFL_MAX_NOTES];
    int prMarks;
    int prBoxY0, prBoxY1, prGroupDT, prGroupDK, prMarkToggle;

    int plScroll;
    int plBrush;
    int plSel;
    int plTool;
    int plCurT, plCurBar;
    int plFocus;
    int plGhostDX, plGhostDY;
    int plMoved;

    int padRec;
    uint32_t recPass[DSFL_CHANNELS];
    int padRepeat;
    int padHeld;
    int padKey;
    uint32_t padSlot;
    int padBank;
    int padLastStep, padLastCh;
    int padMode;
    int chKey, chScale, chType, chOct;
    int chHeld, chN;
    int8_t chSemis[5];
    int16_t chNote[5];
    int chStart;
    int xyX, xyY, xyLatch, xyRes, xyActive;

    int mixSel;

    Browser br;
    char lastBrowseDir[DSFL_PATH_MAX];
    int brScroll;
    char brPreview[DSFL_PATH_MAX + 16];
    char brInfo[64];

    int tweak;
    int twParam, twStart;
    int twPreview;
    int picker;
    int plugOpen;
    int dd, ddX, ddY, ddW, ddScroll, ddDrag, ddFresh, ddDirty;
    int fileOpen, fileSel;
    int menuTab, helpPage, helpMore;
    int setMetro, setAutosave, setKnob;
    uint32_t lastAutosave;
    int vibX, vibDir, vibEnergy;
    char projFile[40];
    int fileScroll, fileConfirm;
    uint32_t fileTapAt;
    int plBrushAudio;
    Clip plBrushCut;
    int brTarget;
    int brKits;
    int brKitsSet;
    int followLock;
    int brKitN;
    int brKitDemo;
    int fileTpl, tplSel, tplScroll;
    int setSkin, setVis;
    int lookRole;
    int helpMods;
    int drawing, drawIdx, drawVal, drawDirty;
    int shareOpen;
    int webOpen;
    char sharePath[DSFL_PATH_MAX];
    int tut, tutStep, tutMenu;
    uint32_t tutFrame;
    int tutSaved, tutExported;
    int kbOpen, kbTarget, kbIdx, kbShift;
    char kbBuf[16];
    int setCountIn;
    int setLoud;
    int ddCh;
    int chopSel;
    int chopHear;
    int waveDirty;
    int presetPend, presetPendT;
    int padSlicer, padHit;
    uint16_t padDirty;
    int undoStale;

    int drag;
    int dragA, dragB, dragC;
    int hint;

    int autoRec;
    int plRows, plLane, plPt;
    int popup;
    char popTitle[28];
    char popText[3][44];
    int chopOpen;
    int recOpen;
    int expOpen;
    int syrReq;
} App;

void app_status(App *a, const char *msg);
void app_popup(App *a, const char *title, const char *l1, const char *l2, const char *l3);
void app_lock(void);
void app_unlock(void);

#endif
