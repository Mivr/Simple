#ifndef TOOLS_LAKE_PRINT_TESTS_LAKEKIT_H
#define TOOLS_LAKE_PRINT_TESTS_LAKEKIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/lake/print/lakeprint.h"

enum {
    LAKEKIT_GROUP_MAX = 4 * RAWFILE_MIN_GROUP_BYTES,
    LAKEKIT_AREA_BYTES = LAKEKIT_GROUP_MAX + RAWFILE_COMMIT_BYTES,
    LAKEKIT_MEMORY_BYTES = LAKEPRINT_FIXED_BYTES + LAKEKIT_AREA_BYTES
};

typedef struct lakekit_spec {
    uint16_t system;
    uint16_t kind;
    uint64_t seq;
    int64_t time_us;
    uint32_t len;
} lakekit_spec;

bool lakekit_open(ports_kfs_t files, core_str_t name, uint64_t seed);
bool lakekit_event(const lakekit_spec *spec);
bool lakekit_received(const lakekit_spec *spec, uint64_t origin_offset);
bool lakekit_open_record(void);
bool lakekit_alter_last(uint32_t byte_at);
uint64_t lakekit_next_offset(void);
uint64_t lakekit_synced_end(void);
uint64_t lakekit_last_group(void);
uint64_t lakekit_groups(void);
bool lakekit_commit(void);
bool lakekit_tear(void);
unsigned char lakekit_payload_byte(uint16_t system, uint64_t seq, uint32_t index);

#endif
