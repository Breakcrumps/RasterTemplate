#ifndef FXAA_H
#define FXAA_H

#include <stdint.h>

void fxaa_apply(
    uint8_t *restrict dst, const uint8_t *restrict src,
    float *restrict luma_buf, int w, int h
);

#endif
