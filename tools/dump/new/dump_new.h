#ifndef TOOLS_DUMP_NEW_DUMP_NEW_H
#define TOOLS_DUMP_NEW_DUMP_NEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"

enum { DUMP_NEW_LINE_BYTES = 8192, DUMP_NEW_SYNC_ROWS = 4, DUMP_NEW_QUALIFIED_BYTES = 112 };

enum { DUMP_NEW_PHASE3 = 0, DUMP_NEW_VENUE = 1, DUMP_NEW_NOTIFY = 2, DUMP_NEW_MONEY = 4, DUMP_NEW_OUTSIDE = 8 };

typedef enum {
    DUMP_NEW_OK = 0,
    DUMP_NEW_ARG,
    DUMP_NEW_REPLAY,
    DUMP_NEW_SINK,
    DUMP_NEW_LINE_TOO_LONG,
    DUMP_NEW_SELECTOR,
    DUMP_NEW_UNCLASSIFIED
} dump_new_rc;

typedef enum { DUMP_NEW_COMPARED = 1, DUMP_NEW_DERIVED, DUMP_NEW_STARTING_EMPTY, DUMP_NEW_NOT_COMPARED_YET } dump_new_class;

typedef struct dump_new_sink {
    void *context;
    bool (*line)(void *context, core_str_t text);
} dump_new_sink;

typedef struct dump_new_writer dump_new_writer;

typedef void (*dump_new_printer)(dump_new_writer *writer);

struct dump_new_writer {
    const evreplay *replay;
    dump_new_sink sink;
    size_t length;
    uint64_t lines;
    unsigned families;
    dump_new_rc failure;
    bool open;
    dump_new_printer money;
    char text[DUMP_NEW_LINE_BYTES];
};

typedef struct dump_new_work {
    evreplay replay;
    rawfile_guard guard;
    dump_new_writer writer;
} dump_new_work;

typedef struct dump_new_config {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    evplan_tables tables;
    unsigned char *memory;
    size_t memory_bytes;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    dump_new_sink sink;
    dump_new_work *work;
    unsigned families;
    dump_new_printer money;
} dump_new_config;

typedef struct dump_new_report {
    dump_new_rc result;
    evreplay_report replay;
    uint64_t lines;
    uint16_t system;
    const char *selector;
} dump_new_report;

typedef struct dump_new_selector {
    uint16_t system;
    uint16_t number;
    uint16_t position;
    uint16_t reserved;
    const evplan_instance *instance;
    const ev_selector *declared;
    char qualified[DUMP_NEW_QUALIFIED_BYTES];
} dump_new_selector;

typedef struct dump_new_row {
    const char *name;
    dump_new_class kind;
    const char *printed;
    const char *compared_by;
} dump_new_row;

typedef bool (*dump_new_visit_fn)(void *context, const dump_new_selector *selector);

extern const dump_new_row dump_new_rows[];
extern const size_t dump_new_row_count;
extern const char *const dump_new_no_old_keys[];
extern const size_t dump_new_no_old_key_count;

void dump_new_writer_init(dump_new_writer *writer, const evreplay *replay, dump_new_sink sink);
void dump_new_families(dump_new_writer *writer, unsigned families);
void dump_new_begin(dump_new_writer *writer, const char *name);
void dump_new_unsigned(dump_new_writer *writer, const char *key, uint64_t value);
void dump_new_signed(dump_new_writer *writer, const char *key, int64_t value);
void dump_new_hex(dump_new_writer *writer, const char *key, const uint8_t *bytes, size_t count);
void dump_new_text(dump_new_writer *writer, const char *key, const char *bytes, size_t capacity);
void dump_new_string(dump_new_writer *writer, const char *key, core_str_t text);
void dump_new_end(dump_new_writer *writer);
void dump_new_fail(dump_new_writer *writer, dump_new_rc failure);
dump_new_rc dump_new_status(const dump_new_writer *writer);

const dump_new_row *dump_new_row_of(const char *selector);
bool dump_new_has_no_old_line(const char *line);
bool dump_new_walk(const evreplay *replay, const ev_application *application, dump_new_visit_fn visit, void *context);
const void *dump_new_state_of(dump_new_writer *writer, const char *selector, uint32_t bytes);

void dump_new_calendar(dump_new_writer *writer);
void dump_new_people(dump_new_writer *writer);
void dump_new_reservations(dump_new_writer *writer);
void dump_new_feedback(dump_new_writer *writer);
void dump_new_shifts(dump_new_writer *writer);
void dump_new_contracts(dump_new_writer *writer);
void dump_new_labour(dump_new_writer *writer);
void dump_new_viva(dump_new_writer *writer);
void dump_new_outside_venue(dump_new_writer *writer);
void dump_new_outside_money(dump_new_writer *writer);
void dump_new_notify(dump_new_writer *writer);
void dump_new_front_people(dump_new_writer *writer);
void dump_new_money(dump_new_writer *writer);
void dump_new_sync(dump_new_writer *writer);
void dump_new_starting_empty(dump_new_writer *writer, const ev_application *application);

dump_new_rc dump_new_classify(const evreplay *replay, const ev_application *application, dump_new_report *report);
dump_new_rc dump_new_print(dump_new_writer *writer, const ev_application *application, dump_new_report *report);
dump_new_rc dump_new_run(const dump_new_config *config, dump_new_report *report);

#endif
