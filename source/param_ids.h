#ifndef DSFL_PARAM_IDS_H
#define DSFL_PARAM_IDS_H

#include "engine.h"
#include "syrum/synth.h"

typedef enum {
    P_BPM = 0,
    P_SWING,
    P_CH_VOL,
    P_CH_PAN,
    P_CH_PITCH,
    P_CH_FX,
    P_PAT_LEN,
    P_NOTE_VEL,
    P_NOTE_LEN,
    P_SNAP,
    P_MIX_VOL,
    P_MIX_PAN,
    P_MIX_SEND,
    P_DLY_TIME,
    P_DLY_FB,
    P_CLIP_THRES,
    P_CLIP_POST,
    P_PRESET,
    P_SYN0,
    P_EQ_LO = P_SYN0 + SP_COUNT,
    P_EQ_MID,
    P_EQ_HI,
    P_MIX_REV,
    P_REV_SIZE,
    P_REV_DAMP,
    P_CH_DRIVE,
    P_CH_FINE,
    P_MIX_DUCK,
    P_MIX_DUCK_AMT,
    P_MIX_DUCK_REL,
    P_SYR_CUT,
    P_SYR_RES,
    P_SYR_WT,
    P_SYR_VERB,
    P_SYR_X0,
    P_COUNT = P_SYR_X0 + NP
} Param;

_Static_assert(P_COUNT < 256, "automation lanes store the parameter in a byte");

#endif
