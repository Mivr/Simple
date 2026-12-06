#ifndef TOOLS_CONVERT_FRAME_CONVERT_H
#define TOOLS_CONVERT_FRAME_CONVERT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    CONVERT_OLD_HEADER_BYTES = 32,
    CONVERT_OLD_RECORD_BYTES = 104,
    CONVERT_OLD_EVENT_BYTES = 96,
    CONVERT_OLD_PAYLOAD_BYTES = 72,
    CONVERT_OLD_WINDOW_RECORDS = 64,
    CONVERT_OLD_CALLED = 0x0F40,
    CONVERT_OLD_CALLED_VERSION = 1,
    CONVERT_OLD_CALLED_BYTES = 16,
    CONVERT_CALL_BYTES = 8,
    CONVERT_NAME_MAX_BYTES = 46,
    CONVERT_TEMPORARY_BYTES = 56,
    CONVERT_TEMPORARY_LAST = 9999,
    CONVERT_MAX_MAPPINGS = 16,
    CONVERT_MICROS = 1000000
};

typedef enum convert_rc {
    CONVERT_OK = 0,
    CONVERT_ARG,
    CONVERT_WIRING,
    CONVERT_CALL_ENTRY,
    CONVERT_CLAIMS,
    CONVERT_EXISTS,
    CONVERT_OLD_MISSING,
    CONVERT_OLD_IO,
    CONVERT_OLD_CORRUPT,
    CONVERT_NAMES,
    CONVERT_FILE,
    CONVERT_CALL,
    CONVERT_UNMAPPED,
    CONVERT_MAPPING,
    CONVERT_KIND,
    CONVERT_NO_CALL_KIND,
    CONVERT_LAYOUT,
    CONVERT_RANGE,
    CONVERT_TIME,
    CONVERT_FULL,
    CONVERT_PASS,
    CONVERT_REPLAY,
    CONVERT_MOVE
} convert_rc;

typedef enum convert_time { CONVERT_TIME_RULES = 0, CONVERT_TIME_WHEN, CONVERT_TIME_EXACT } convert_time;

typedef struct convert_old {
    uint16_t type;
    uint8_t version;
    uint8_t flags;
    uint32_t corr;
    uint64_t seq;
    uint64_t mono_ms;
    uint64_t offset;
    unsigned char payload[CONVERT_OLD_PAYLOAD_BYTES];
} convert_old;

typedef struct convert_call {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
} convert_call;

typedef struct convert_event {
    uint16_t system;
    uint16_t kind;
    uint32_t len;
    const unsigned char *payload;
    convert_time time;
    int64_t when;
} convert_event;

typedef struct convert convert;

typedef bool (*convert_claim_fn)(uint16_t type);
typedef convert_rc (*convert_record_fn)(void *context, const convert_old *record, convert *frame);
typedef convert_rc (*convert_flush_fn)(void *context, convert *frame);
typedef convert_rc (*convert_after_fn)(void *context, const evreplay *replay, convert *frame);

typedef struct convert_mapping {
    convert_claim_fn claims;
    convert_record_fn record;
    convert_flush_fn flush;
    convert_after_fn after;
    void *context;
} convert_mapping;

typedef ports_kfs_err_t (*convert_move_fn)(void *context, core_str_t source, core_str_t target);

typedef struct convert_mover {
    convert_move_fn move;
    void *context;
} convert_mover;

typedef struct convert_config {
    const ev_application *application;
    ports_kfs_t old_files;
    core_str_t old_name;
    ports_kfs_t files;
    core_str_t name;
    convert_mover mover;
    ports_random_t random;
    const convert_mapping *mappings;
    uint16_t mapping_count;
    uint32_t group_bytes;
    uint32_t window_bytes;
    evplan_tables tables;
    void *scratch;
    uint32_t scratch_bytes;
    unsigned char *memory;
    size_t memory_bytes;
} convert_config;

typedef struct convert_report {
    convert_rc result;
    rawfile_rc file;
    evreplay_rc replay;
    evwire_report wiring;
    evcat_validity validity;
    uint64_t old_records;
    uint64_t old_torn_bytes;
    uint64_t old_offset;
    uint64_t old_seq;
    uint16_t old_type;
    uint16_t system;
    uint16_t kind;
    bool in_tail;
    const char *field;
    uint64_t value;
    uint64_t events;
    uint64_t deliveries;
    uint64_t groups;
    char temporary[CONVERT_TEMPORARY_BYTES];
} convert_report;

typedef struct convert_reader {
    uint64_t size;
    uint64_t count;
    uint64_t index;
    uint64_t next_seq;
    uint64_t window_first;
    uint32_t window_records;
} convert_reader;

typedef struct convert_run_state {
    bool open;
    bool called;
    bool splittable;
    uint32_t corr;
    uint64_t records;
    convert_call call;
    int64_t call_time;
    uint64_t call_seq[EV_MAX_SYSTEMS];
} convert_run_state;

struct convert {
    convert_config config;
    convert_report report;
    convert_reader reader;
    convert_run_state run;
    rawfile file;
    rawfile_guard guard;
    rawfile_guard replay_guard;
    evreplay replay;
    unsigned char *group;
    unsigned char *staged;
    unsigned char *window;
    unsigned char *replay_memory;
    size_t replay_bytes;
    uint32_t area_bytes;
    uint32_t group_used;
    uint32_t staged_used;
    convert_rc failure;
    uint64_t next_seq[EV_MAX_SYSTEMS];
    int64_t last_time[EV_MAX_SYSTEMS];
    uint16_t call_kind[EV_MAX_SYSTEMS];
};

size_t convert_memory_bytes(const convert_config *config);
convert_rc convert_run(convert *frame, const convert_config *config, convert_report *report);
convert_rc convert_emit(convert *frame, const convert_event *event, ev_head *written);

#endif
