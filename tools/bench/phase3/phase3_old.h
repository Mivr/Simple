#ifndef TOOLS_BENCH_PHASE3_PHASE3_OLD_H
#define TOOLS_BENCH_PHASE3_PHASE3_OLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/old/dump_old.h"

enum {
    PHASE3_OLD_FILES = 4,
    PHASE3_OLD_DATA_BYTES = 33554432,
    PHASE3_OLD_STORAGE_BYTES = PHASE3_OLD_DATA_BYTES + 1048576,
    PHASE3_OLD_ROUNDS_MAX = 100000
};

typedef struct phase3_old_room {
    simfs_t files;
    hub_t hub;
    dump_old_writer writer;
    dump_old_report report;
    uint32_t rounds;
    uint64_t bytes;
    _Alignas(64) unsigned char memory[DUMP_OLD_MEMORY_BYTES];
    _Alignas(16) unsigned char storage[PHASE3_OLD_STORAGE_BYTES];
} phase3_old_room;

bool phase3_old_replay(phase3_old_room *room, core_str_t log, uint32_t rounds);
bool phase3_old_print(const phase3_old_room *room, core_buf_t *out);

#endif
