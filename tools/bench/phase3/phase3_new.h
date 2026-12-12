#ifndef TOOLS_BENCH_PHASE3_PHASE3_NEW_H
#define TOOLS_BENCH_PHASE3_PHASE3_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    PHASE3_FILES = 4,
    PHASE3_DATA_BYTES = 33554432,
    PHASE3_STORAGE_BYTES = PHASE3_DATA_BYTES + 1048576,
    PHASE3_ROUNDS_MAX = 100000,
    PHASE3_REFUSAL_LIMIT = 16,
    PHASE3_OPEN_TIME = 1760000000,
    PHASE3_RANDOM_SEED = 67
};

typedef enum { PHASE3_VERIFY = 0, PHASE3_FOLD_ONLY, PHASE3_REFOLD } phase3_pass;

typedef struct phase3_marks {
    uint64_t floor;
    uint64_t step;
    uint64_t drain;
    uint64_t push;
} phase3_marks;

typedef struct phase3_plan_room {
    evplan plan;
    evwire_report wiring;
    _Alignas(8) evplan_kind kinds[CLUB_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[CLUB_PLAN_REFS];
    _Alignas(8) evplan_instance instances[CLUB_PLAN_INSTANCES];
} phase3_plan_room;

typedef struct phase3_replay_room {
    simfs_t files;
    rawfile_guard guard;
    evreplay replay;
    evreplay_config replaying;
    evreplay_report replayed;
    evhost host;
    evhost_config hosting;
    evhost_report hosted;
    simclock_t clock;
    simrng_t random;
    bool held;
    phase3_pass pass;
    uint32_t rounds;
    uint64_t bytes;
    uint64_t drain;
    uint64_t verify_from;
    uint64_t verify_to;
    uint64_t records;
    int result;
    _Alignas(16) unsigned char storage[PHASE3_STORAGE_BYTES];
} phase3_replay_room;

phase3_marks phase3_marks_of(void);
uint64_t phase3_step_bound(const evplan *plan, uint16_t system);
bool phase3_plan_print(phase3_plan_room *room, core_buf_t *out);
core_str_t phase3_file_name(void);
bool phase3_replay_run(phase3_replay_room *room, core_str_t file, phase3_pass pass, uint32_t rounds);
bool phase3_replay_print(const phase3_replay_room *room, core_buf_t *out);

#endif
