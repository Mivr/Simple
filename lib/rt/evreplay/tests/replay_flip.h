#ifndef LIB_RT_EVREPLAY_TESTS_REPLAY_FLIP_H
#define LIB_RT_EVREPLAY_TESTS_REPLAY_FLIP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evreplay/tests/replay_kit.h"

enum { FLIP_PARTS = 8 };

typedef struct flip_tally {
    uint32_t wrong;
    uint64_t first_wrong;
    bool ready;
} flip_tally;

flip_tally flip_raw_part(uint32_t part);
flip_tally flip_sealed_part(uint32_t part);

#endif
