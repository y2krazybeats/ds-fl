#ifndef DSFL_AUTOMATION_H
#define DSFL_AUTOMATION_H

#include "engine.h"

#define AUTO_CH_GAIN 1
#define AUTO_SYRUM 2

extern volatile uint8_t g_autoHold;
extern volatile uint8_t g_autoMoved;
extern void (*g_autoSyrum)(int id, int v);

int auto_param_ok(int param);
int auto_per_channel(int param);
int auto_range(int param, int *min, int *max);
const char *auto_param_name(int param);
int auto_read(const Project *p, int param, int idx);
void auto_write(Project *p, int param, int idx, int v);
int auto_syrum_id(int param);
int auto_syrum_param(int id);
void auto_init(void);

int auto_find(const Project *p, int param, int idx);
int auto_count(const Project *p);
int auto_add(Project *p, int param, int idx);
void auto_remove(Project *p, int lane);
void auto_channel_deleted(Project *p, int ch);
void auto_channel_inserted(Project *p, int ch);

int auto_value_at(const AutoLane *l, uint32_t t, int *out);
int auto_point_near(const AutoLane *l, uint32_t t0, uint32_t t1);
int auto_point_put(AutoLane *l, uint32_t t, int v);
void auto_point_del(AutoLane *l, int k);
void auto_clear_between(AutoLane *l, uint32_t a, uint32_t b);
int auto_point_move(AutoLane *l, int k, uint32_t t, int v);
void auto_record(AutoLane *l, uint32_t from, uint32_t t, int v);
void auto_thin(AutoLane *l, int target);
void auto_simplify(AutoLane *l, uint32_t t0, uint32_t t1, int tol);
uint32_t auto_span(const Project *p);

uint32_t auto_apply(Project *p, uint32_t pos);
void auto_sync_targets(Project *dst, const Project *src);

#endif
