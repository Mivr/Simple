#ifndef LIB_RT_RAWFILE_TESTS_RAWFILE_FIXTURE_H
#define LIB_RT_RAWFILE_TESTS_RAWFILE_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    FIXTURE_GROUP_MAX = RAWFILE_MIN_GROUP_BYTES,
    FIXTURE_BIG_GROUP_MAX = 4 * RAWFILE_MIN_GROUP_BYTES,
    FIXTURE_BUFFER_BYTES = FIXTURE_BIG_GROUP_MAX + RAWFILE_COMMIT_BYTES + 64,
    FIXTURE_DATA_CAP = 2 * 1024 * 1024,
    FIXTURE_FILES = 8,
    FIXTURE_MAX_VISITS = 128,
    FIXTURE_SYSTEM = 1,
    FIXTURE_KIND = 4097,
    FIXTURE_LEN = 20,
    FIXTURE_EVENT_BYTES = 72,
    FIXTURE_SEED = 1
};

typedef struct fixture_visit {
    uint64_t offset;
    uint64_t group;
    uint64_t seq;
    uint32_t size;
    rawfile_type type;
} fixture_visit;

typedef struct fixture_visits {
    fixture_visit visits[FIXTURE_MAX_VISITS];
    uint32_t count;
    uint32_t refuse_at;
} fixture_visits;

typedef struct tear_state {
    simfs_t *simulated;
    ports_kfs_t inner;
    uint32_t appends;
    uint32_t arm_before;
    simfs_fault_t first;
    simfs_fault_t second;
    core_str_t refused;
    ports_kfs_err_t refusal;
} tear_state;

bool fixture_start(void);
simfs_t *fixture_fs(void);
ports_kfs_t fixture_port(void);
core_str_t fixture_name(void);
unsigned char *fixture_buffer(void);
unsigned char *fixture_group_area(void);
bool fixture_fault(simfs_fault_kind_t kind, uint64_t arg);

rawfile_open_args fixture_args(rawfile_guard *guard, fixture_visits *visits);
rawfile_rc fixture_open(rawfile *file, rawfile_guard *guard, fixture_visits *visits, rawfile_opened *opened);
rawfile_rc fixture_open_with(rawfile *file, const rawfile_open_args *args, fixture_visits *visits, rawfile_opened *opened);
bool fixture_visit_record(void *context, const rawfile_record *record);

uint32_t fixture_put_events(unsigned char *where, uint32_t cap, uint64_t first_seq, uint32_t count);
uint32_t fixture_put_sized(unsigned char *where, uint32_t cap, uint64_t seq, uint32_t len);
rawfile_rc fixture_commit(rawfile *file, uint64_t first_seq, uint32_t count);
bool fixture_make_file(rawfile *file, uint32_t groups, uint32_t per_group);

uint64_t fixture_size(void);
bool fixture_read(uint64_t offset, unsigned char *into, uint32_t count);
bool fixture_append_raw(const unsigned char *bytes, uint32_t count);
bool fixture_replace_raw(const unsigned char *bytes, uint32_t count);
bool fixture_exists(core_str_t name);
bool fixture_flip(uint64_t offset);
bool fixture_write_at(uint64_t offset, const unsigned char *bytes, uint32_t count);

ports_kfs_t tear_port(tear_state *tear, uint32_t arm_before, simfs_fault_t first, simfs_fault_t second);

#endif
