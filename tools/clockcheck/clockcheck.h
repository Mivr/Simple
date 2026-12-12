#ifndef TOOLS_CLOCKCHECK_CLOCKCHECK_H
#define TOOLS_CLOCKCHECK_CLOCKCHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/rawfile/rawfile.h"

enum { CLOCKCHECK_BINDINGS = 64, CLOCKCHECK_PROCESSES = 4096, CLOCKCHECK_LINE_BYTES = 256, CLOCKCHECK_NONE = 0xFFFF };

typedef enum {
    CLOCKCHECK_OK = 0,
    CLOCKCHECK_ARG,
    CLOCKCHECK_FILE,
    CLOCKCHECK_FAILED,
    CLOCKCHECK_SKIPPED,
    CLOCKCHECK_SINK
} clockcheck_rc;

typedef enum {
    CLOCKCHECK_NO_RULE = 0,
    CLOCKCHECK_L1,
    CLOCKCHECK_L2,
    CLOCKCHECK_L3,
    CLOCKCHECK_L4,
    CLOCKCHECK_L5,
    CLOCKCHECK_L6
} clockcheck_rule;

typedef enum {
    CLOCKCHECK_OTHER = 0,
    CLOCKCHECK_TICK,
    CLOCKCHECK_WAKE,
    CLOCKCHECK_REFUSAL,
    CLOCKCHECK_STARTED,
    CLOCKCHECK_SHORT
} clockcheck_class;

typedef struct clockcheck_event {
    clockcheck_class class;
    uint16_t system;
    uint16_t scope;
    uint64_t group;
    int64_t time_us;
    clock_tick tick;
    clock_wake wake;
} clockcheck_event;

typedef struct clockcheck_binding {
    uint16_t system;
    uint16_t scope;
    uint16_t tick_kind;
    uint16_t wake_kind;
    bool ticked;
    bool dense;
    bool skipped;
    bool placed;
    bool waked;
    bool bounded;
    bool soft;
    bool refused;
    bool unsure_open;
    uint32_t last_at;
    uint64_t dense_ticks;
    int64_t tick_second;
    int64_t due;
    int64_t bound;
    int64_t soft_due;
    int64_t refused_bound;
} clockcheck_binding;

typedef struct clockcheck_process {
    int64_t offset;
    int64_t last_s;
    bool placed;
    bool sure;
} clockcheck_process;

typedef struct clockcheck_report {
    clockcheck_rc result;
    clockcheck_rule rule;
    uint16_t system;
    uint16_t scope;
    uint32_t process;
    uint32_t processes;
    uint64_t group;
    uint64_t ticks;
    uint64_t wakes;
    uint64_t refusals;
    uint64_t first_ticks;
    uint64_t dense_ticks;
    uint64_t holds;
    uint32_t hold_most_s;
    uint32_t skips;
    rawfile_rc file;
} clockcheck_report;

typedef struct clockcheck_sink {
    void *context;
    bool (*line)(void *context, core_str_t text);
} clockcheck_sink;

typedef struct clockcheck_work {
    const ev_application *application;
    clockcheck_sink sink;
    bool controlled;
    bool in_process;
    bool unsure;
    bool stamped;
    bool surveying;
    uint16_t binding_count;
    uint64_t start_group;
    int64_t last_us;
    clockcheck_process place;
    clockcheck_report report;
    clockcheck_process processes[CLOCKCHECK_PROCESSES];
    rawfile file;
    rawfile_guard guard;
    clockcheck_binding bindings[CLOCKCHECK_BINDINGS];
    char line[CLOCKCHECK_LINE_BYTES];
} clockcheck_work;

typedef struct clockcheck_config {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    clockcheck_sink sink;
    clockcheck_work *work;
    bool controlled;
} clockcheck_config;

bool clockcheck_begin(clockcheck_work *work, const ev_application *application, clockcheck_sink sink, bool controlled);
bool clockcheck_survey(clockcheck_work *work, const clockcheck_event *event);
void clockcheck_rewind(clockcheck_work *work);
bool clockcheck_feed(clockcheck_work *work, const clockcheck_event *event);
clockcheck_rc clockcheck_end(clockcheck_work *work, clockcheck_report *report);
bool clockcheck_classify(const clockcheck_work *work, const rawfile_record *record, clockcheck_event *event);
clockcheck_rc clockcheck_run(const clockcheck_config *config, clockcheck_report *report);
const char *clockcheck_rule_name(clockcheck_rule rule);

#endif
