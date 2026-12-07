#ifndef TOOLS_CONVERT_FRAME_TESTS_FIXTURE_MAP_H
#define TOOLS_CONVERT_FRAME_TESTS_FIXTURE_MAP_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/convert/frame/convert.h"
#include "tools/convert/frame/tests/fixture_app.h"

enum {
    OLD_NOTE = 0x0141,
    OLD_STAMPED = 0x0142,
    OLD_HELD = 0x0143,
    OLD_POST = 0x0241,
    OLD_STRANGE = 0x0999,
    OLD_FIXTURE_VERSION = 1
};

typedef struct fixture_old_note {
    uint64_t key;
    int32_t amount;
    uint32_t mark;
    int64_t when;
} fixture_old_note;

typedef struct fixture_map_state {
    bool held;
    bool figures;
    bool ignore_failures;
    bool emit_outside_scope;
    bool short_payload;
    fixture_note pending;
    int64_t last_note_time;
    uint64_t records;
    uint64_t flushes;
    uint64_t afters;
    uint64_t seen_noted;
    int64_t seen_total;
} fixture_map_state;

convert_mapping fixture_mapping(fixture_map_state *state);
convert_mapping fixture_rival_mapping(void);
convert_mapping fixture_greedy_mapping(void);
convert_mapping fixture_everything_mapping(fixture_map_state *state);

#endif
