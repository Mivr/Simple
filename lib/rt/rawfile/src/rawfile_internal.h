#ifndef LIB_RT_RAWFILE_SRC_RAWFILE_INTERNAL_H
#define LIB_RT_RAWFILE_SRC_RAWFILE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"

enum { RAWFILE_CRC_SLICES = 8, RAWFILE_CRC_ENTRIES = 256 };

extern const uint32_t rawfile_crc_tables[RAWFILE_CRC_SLICES][RAWFILE_CRC_ENTRIES];

enum {
    RAWFILE_SIZE_AT = 4,
    RAWFILE_SYSTEM_AT = 8,
    RAWFILE_TYPE_AT = 10,
    RAWFILE_ZERO_AT = 11,
    RAWFILE_DETAIL_AT = 12,
    RAWFILE_ORIGIN_SEQ_AT = 16,
    RAWFILE_ORIGIN_OFFSET_AT = 24,
    RAWFILE_BODY_AT = 16,
    RAWFILE_GROUP_BYTES_AT = 16,
    RAWFILE_RECORDS_AT = 20,
    RAWFILE_GROUP_NUMBER_AT = 24,
    RAWFILE_COMMIT_VALUE_AT = 32,
    RAWFILE_COMMIT_BODY_BYTES = 24,
    RAWFILE_HEADER_VERSION_AT = 8,
    RAWFILE_HEADER_SIZE_AT = 12,
    RAWFILE_HEADER_GROUP_MAX_AT = 16,
    RAWFILE_HEADER_FRAME_AT = 20,
    RAWFILE_HEADER_VALUE_AT = 24,
    RAWFILE_HEADER_ZERO_AT = 32,
    RAWFILE_HEADER_CRC_AT = 60,
    RAWFILE_MAGIC_BYTES = 8,
    RAWFILE_VALUE_BYTES = 8,
    RAWFILE_IMPORT_BEGUN = 1,
    RAWFILE_BEGUN_BODY_BYTES = 8,
    RAWFILE_CREATED_IMPORT_BYTES = RAWFILE_HEADER_BYTES + RAWFILE_FRAME_BYTES + RAWFILE_BEGUN_BODY_BYTES +
                                   RAWFILE_COMMIT_BYTES,
    RAWFILE_MARK_NAME_BYTES = PORTS_KFS_NAME_MAX,
    RAWFILE_ALIGN = 8
};

typedef struct rawfile_commit_fields {
    uint32_t group_bytes;
    uint32_t records;
    uint64_t group_number;
    uint64_t file_value;
} rawfile_commit_fields;

typedef struct rawfile_walk_state {
    rawfile *file;
    const rawfile_open_args *args;
    rawfile_opened *opened;
    uint64_t size;
    uint64_t start;
    uint64_t number;
    uint64_t window_at;
    uint32_t window_bytes;
    uint32_t header_crc;
} rawfile_walk_state;

uint16_t rawfile_load16(const unsigned char *bytes);
uint32_t rawfile_load32(const unsigned char *bytes);
uint64_t rawfile_load64(const unsigned char *bytes);
void rawfile_store16(unsigned char *bytes, uint16_t value);
void rawfile_store32(unsigned char *bytes, uint32_t value);
void rawfile_store64(unsigned char *bytes, uint64_t value);
bool rawfile_aligned(const void *pointer);
uint64_t rawfile_round8(uint64_t value);
bool rawfile_all_zero(const unsigned char *bytes, uint64_t from, uint64_t until);
rawfile_rc rawfile_rc_of(ports_kfs_err_t err);

bool rawfile_decode(const unsigned char *bytes, uint32_t available, uint64_t offset, rawfile_record *record);
rawfile_commit_fields rawfile_commit_of(const rawfile_record *record);
bool rawfile_is_commit_frame(const unsigned char *bytes, uint32_t available, uint64_t value);
void rawfile_put_commit(unsigned char *record, const rawfile_commit_fields *fields);

void rawfile_header_build(unsigned char *header, uint32_t group_max, const unsigned char *value);
bool rawfile_header_check(const unsigned char *header, uint32_t *group_max, uint64_t *value);

rawfile_rc rawfile_create(const rawfile_open_args *args, uint64_t *size);
rawfile_rc rawfile_walk(rawfile_walk_state *walk);
rawfile_rc rawfile_cut(const rawfile_walk_state *walk, const unsigned char *tail, uint64_t length);

bool rawfile_mark_name(core_str_t name, char *mark, core_str_t *out);
rawfile_rc rawfile_mark_probe(const rawfile_open_args *args, rawfile_opened *opened);
void rawfile_mark_write(ports_kfs_t files, core_str_t name, uint64_t synced_end);

#endif
