#ifndef LIB_MOD_SAMPLE_SAMPLE_H
#define LIB_MOD_SAMPLE_SAMPLE_H

#include <stdbool.h>

typedef struct {
    int width;
    int height;
} sample_size;

bool sample_fits(const sample_size *size, int limit);

#endif
