#ifndef LIB_RT_RAWFILE_TESTS_RAWFILE_RESOLVE_MODEL_H
#define LIB_RT_RAWFILE_TESTS_RAWFILE_RESOLVE_MODEL_H

#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"

typedef struct model_image {
    const unsigned char *bytes;
    uint64_t size;
    uint64_t synced_end;
} model_image;

uint32_t model_origin_bytes(const rawfile_record *record);
uint64_t model_origin_end(const rawfile_record *record);
rawfile_rc model_resolve(const model_image *image, const rawfile_record *record);

#endif
