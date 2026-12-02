#ifndef LIB_DRV_BLOBS_TESTS_CRASH_KIT_H
#define LIB_DRV_BLOBS_TESTS_CRASH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/tests/fixture.h"

enum { CRASH_PART = 40, CRASH_PARTS = 3, CRASH_BODY = 200, CRASH_DURABLE_STREAM = 1, CRASH_STREAM = 4, CRASH_BODY_SEED = 9 };

bool crash_prepare(void);
void crash_parts(uint32_t from);
void crash_close(void);
bool crash_put(void);
bool crash_stream_durable(void);
bool crash_body_durable(void);
bool crash_recovered(bool pushed_stream, bool pushed_body);

#endif
