#ifndef LIB_RT_RAWFILE_TESTS_RAWFILE_SIDE_H
#define LIB_RT_RAWFILE_TESTS_RAWFILE_SIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

enum { SIDE_HEAD_BYTES = 48, SIDE_RECORDS_MAX = 96, SIDE_IMAGE_BYTES = 1024 * 1024 };

typedef struct side_record {
    uint64_t start;
    uint64_t offset;
    uint64_t length;
    uint64_t file_size;
    uint32_t header_crc;
    uint32_t group_max;
} side_record;

typedef struct side_walk {
    side_record records[SIDE_RECORDS_MAX];
    uint32_t count;
    uint64_t skipped;
    uint64_t size;
    bool present;
} side_walk;

uint32_t side_crc32c(const unsigned char *bytes, uint64_t count);
bool side_snapshot(ports_kfs_t port, core_str_t name);
uint64_t side_snapshot_size(void);
const unsigned char *side_snapshot_bytes(void);
bool side_read(ports_kfs_t port, core_str_t side_name, side_walk *walk);
const unsigned char *side_file_bytes(void);
uint32_t side_copies(const side_walk *walk, uint64_t offset, uint64_t length);
bool side_keeps_every_byte(ports_kfs_t port, core_str_t name, core_str_t side_name);

#endif
