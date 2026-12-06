#ifndef TOOLS_LAKE_PRINT_LAKEPRINT_H
#define TOOLS_LAKE_PRINT_LAKEPRINT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    LAKEPRINT_SYSTEMS = 65536,
    LAKEPRINT_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    LAKEPRINT_TEXT_BYTES = 4096,
    LAKEPRINT_FIXED_BYTES = RAWFILE_ORIGIN_WINDOW_BYTES + LAKEPRINT_WINDOW_BYTES + LAKEPRINT_TEXT_BYTES,
    LAKEPRINT_MIN_MEMORY_BYTES = LAKEPRINT_FIXED_BYTES + RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    LAKEPRINT_MAX_MEMORY_BYTES = LAKEPRINT_FIXED_BYTES + RAWFILE_MAX_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    LAKEPRINT_HEADER_LINE_BYTES = 12,
    LAKEPRINT_COMMIT_LINE_BYTES = 60,
    LAKEPRINT_SYSTEM_LINE_BYTES = 34,
    LAKEPRINT_MARKS_MAX_BYTES = LAKEPRINT_HEADER_LINE_BYTES + LAKEPRINT_COMMIT_LINE_BYTES +
                                (LAKEPRINT_SYSTEMS - 1) * LAKEPRINT_SYSTEM_LINE_BYTES
};

typedef enum {
    LAKEPRINT_OK = 0,
    LAKEPRINT_ARG,
    LAKEPRINT_REPLACED,
    LAKEPRINT_UNREADABLE,
    LAKEPRINT_DAMAGED,
    LAKEPRINT_OUTPUT
} lakeprint_rc;

typedef bool (*lakeprint_write_fn)(void *context, const char *text, size_t length);

typedef struct lakeprint_marks {
    bool committed;
    uint64_t commit_offset;
    uint64_t group_number;
    uint32_t commit_crc;
    bool marked[LAKEPRINT_SYSTEMS];
    uint64_t seq[LAKEPRINT_SYSTEMS];
} lakeprint_marks;

typedef struct lakeprint_args {
    ports_kfs_t files;
    core_str_t name;
    lakeprint_write_fn write;
    void *context;
    unsigned char *memory;
    uint32_t memory_bytes;
} lakeprint_args;

bool lakeprint_marks_read(lakeprint_marks *marks, const char *text, size_t length);
bool lakeprint_marks_write(const lakeprint_marks *marks, lakeprint_write_fn write, void *context);
lakeprint_rc lakeprint_run(const lakeprint_args *args, lakeprint_marks *marks);

#endif
