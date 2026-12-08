#ifndef DSFL_CHOP_H
#define DSFL_CHOP_H
#include <stdint.h>

int chop_even(uint32_t frames, int n, uint32_t *out);
int chop_detect(const int16_t *data, uint32_t frames, uint32_t rate, int max, uint32_t *out);
uint32_t chop_zero(const int16_t *d, uint32_t frames, uint32_t pos, uint32_t win);
void chop_fade(int16_t *d, uint32_t n, uint32_t in, uint32_t out);
int chop_add(uint32_t *m, int n, int max, uint32_t pos);

#endif
