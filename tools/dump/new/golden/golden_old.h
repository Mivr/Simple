#ifndef TOOLS_DUMP_NEW_GOLDEN_GOLDEN_OLD_H
#define TOOLS_DUMP_NEW_GOLDEN_GOLDEN_OLD_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/dump/old/dump_old.h"
#include "tools/parity/old/parity_old.h"

enum {
    GOLDEN_OLD_FILES = 4,
    GOLDEN_OLD_DATA_BYTES = 16777216,
    GOLDEN_OLD_STORAGE_BYTES = GOLDEN_OLD_DATA_BYTES + 65536,
    GOLDEN_OLD_TEXT_BYTES = 4194304,
    GOLDEN_OLD_ROOM_BYTES = 1048576,
    GOLDEN_OLD_VIVA_NIGHTS = 3
};

typedef enum {
    GOLDEN_OLD_EMPTY = 1,
    GOLDEN_OLD_RICH,
    GOLDEN_OLD_SEED,
    GOLDEN_OLD_RAW_SEED,
    GOLDEN_OLD_VENUE,
    GOLDEN_OLD_NOTIFY,
    GOLDEN_OLD_MONEY,
    GOLDEN_OLD_VIVA
} golden_old_log;

typedef enum {
    GOLDEN_OLD_OK = 0,
    GOLDEN_OLD_ARG,
    GOLDEN_OLD_FILES_FAILED,
    GOLDEN_OLD_SEED_FAILED,
    GOLDEN_OLD_DUMP_FAILED,
    GOLDEN_OLD_TEXT_FULL
} golden_old_rc;

typedef struct golden_old_work {
    simfs_t files;
    parity_old_runner runner;
    hub_t hub;
    dump_old_writer writer;
    size_t length;
    unsigned families;
    bool overflow;
    _Alignas(16) unsigned char storage[GOLDEN_OLD_STORAGE_BYTES];
    _Alignas(64) unsigned char memory[DUMP_OLD_MEMORY_BYTES];
    char text[GOLDEN_OLD_TEXT_BYTES];
    unsigned char room[GOLDEN_OLD_ROOM_BYTES];
    unsigned char stripped[GOLDEN_OLD_ROOM_BYTES];
} golden_old_work;

golden_old_rc golden_old_make_log(golden_old_work *work, golden_old_log kind);
golden_old_rc golden_old_replace_seed(golden_old_work *work, const unsigned char *log, size_t bytes);
golden_old_rc golden_old_replace_log(golden_old_work *work, const unsigned char *bytes, size_t count);
golden_old_rc golden_old_read_log(golden_old_work *work, unsigned char *room, size_t capacity, size_t *count);
golden_old_rc golden_old_dump(golden_old_work *work);

#endif
