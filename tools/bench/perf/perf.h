#ifndef TOOLS_BENCH_PERF_PERF_H
#define TOOLS_BENCH_PERF_PERF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_app.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/root/root.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/rt/evplan/evplan.h"
#include "tools/parity/case/case.h"
#include "tools/parity/new/parity_new.h"

enum {
    PERF_TURNS_MOST = 1000000,
    PERF_TOGETHER_MOST = 4,
    PERF_WIDE_GROUP_MOST = 16777216,
    PERF_WIDE_MEMORY_BYTES = 2 * (PERF_WIDE_GROUP_MOST + 40) + 8 * 73728 + 1048576,
    PERF_DIGEST_BYTES = 1474072,
    PERF_DIGEST_ROUNDS_MOST = 1000000,
    PERF_RUN_BYTES = 16777216
};

typedef enum perf_rc { PERF_OK = 0, PERF_E_ARG, PERF_E_START, PERF_E_STEP, PERF_E_REQUEST, PERF_E_SETTLE, PERF_E_STOP } perf_rc;

typedef struct perf_counts {
    uint64_t fsyncs;
    uint64_t writes;
    uint64_t written;
} perf_counts;

typedef struct perf_probe {
    void *context;
    perf_counts (*read)(void *context);
} perf_probe;

typedef struct perf_plan_room {
    evplan plan;
    evwire_report wiring;
    _Alignas(8) evplan_kind kinds[CLUB_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[CLUB_PLAN_REFS];
    _Alignas(8) evplan_instance instances[CLUB_PLAN_INSTANCES];
} perf_plan_room;

typedef struct perf_drive_report {
    uint32_t calls;
    uint32_t errors;
    uint32_t ticks;
    uint32_t reserved;
    uint64_t turns;
    uint64_t sim_ms;
    perf_counts start;
    perf_counts calls_counts;
    perf_counts ticks_counts;
} perf_drive_report;

typedef struct perf_drive_room {
    parity_new_runner runner;
    perf_probe probe;
    const root_config *root;
    uint32_t together;
    uint32_t clients[PERF_TOGETHER_MOST];
    perf_drive_report report;
} perf_drive_room;

const posix_fs_sys_t *perf_sys_counting(void);
perf_counts perf_sys_read(void *context);

const root_config *perf_wide_root(uint32_t group_bytes);
uint64_t perf_sim_disk_bytes(const root_config *root, uint64_t loaded_bytes);
bool perf_sim_room_kept(ports_kfs_t files, const root_config *root);

typedef enum perf_digest_kind { PERF_DIGEST_CRC = 0, PERF_DIGEST_WORDS = 1 } perf_digest_kind;

uint64_t perf_digest_words(const unsigned char *bytes, size_t count);
uint64_t perf_digest_rounds(perf_digest_kind kind, const unsigned char *bytes, size_t count, uint32_t rounds);

bool perf_entries_print(perf_plan_room *room, core_buf_t *out);

perf_rc perf_drive_run(perf_drive_room *room, ports_kfs_t files, const case_file *file);
void perf_drive_print(const perf_drive_report *report, core_buf_t *out);
const char *perf_rc_text(perf_rc result);

#endif
