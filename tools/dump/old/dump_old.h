#ifndef DUMP_OLD_H
#define DUMP_OLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/root/app/app.h"

enum {
    DUMP_OLD_LINE_BYTES = 8192,
    DUMP_OLD_SYNC_SLICES = 4,
    DUMP_OLD_IO_BYTES = DLOG_REC_BYTES * 16,
    DUMP_OLD_MEMORY_BYTES = APP_SLICE_BYTES
};

enum { DUMP_OLD_PHASE3 = 0, DUMP_OLD_VENUE = 1, DUMP_OLD_NOTIFY = 2, DUMP_OLD_MONEY = 4 };

typedef enum dump_old_rc {
    DUMP_OLD_OK = 0,
    DUMP_OLD_ARG,
    DUMP_OLD_OPEN,
    DUMP_OLD_SINK,
    DUMP_OLD_LINE_TOO_LONG,
    DUMP_OLD_SLICE,
    DUMP_OLD_SYNC
} dump_old_rc;

typedef struct dump_old_sink {
    void *context;
    bool (*line)(void *context, core_str_t text);
} dump_old_sink;

typedef struct dump_old_slices {
    const void *context;
    const void *(*slice)(const void *context, uint8_t slice, size_t *bytes);
} dump_old_slices;

typedef struct dump_old_writer {
    const dump_old_slices *slices;
    dump_old_sink sink;
    size_t length;
    uint64_t lines;
    unsigned families;
    dump_old_rc failure;
    bool open;
    _Alignas(8) unsigned char buffer[DUMP_OLD_IO_BYTES];
    char text[DUMP_OLD_LINE_BYTES];
} dump_old_writer;

typedef struct dump_old_printer {
    const char *name;
    void (*print)(dump_old_writer *writer);
    unsigned family;
} dump_old_printer;

typedef struct dump_old_config {
    hub_t *hub;
    void *memory;
    size_t memory_bytes;
    ports_kfs_t files;
    dump_old_sink sink;
    dump_old_writer *writer;
} dump_old_config;

typedef struct dump_old_report {
    dump_old_rc result;
    ports_kfs_err_t files;
    dlog_rc_t log;
    hub_rc_t hub;
    uint64_t events;
    uint64_t torn_bytes;
    uint64_t lines;
    const char *printer;
} dump_old_report;

extern const dump_old_printer dump_old_printers[];
extern const size_t dump_old_printer_count;

void dump_old_writer_init(dump_old_writer *writer, const dump_old_slices *slices, dump_old_sink sink);
void dump_old_families(dump_old_writer *writer, unsigned families);
void dump_old_begin(dump_old_writer *writer, const char *name);
void dump_old_unsigned(dump_old_writer *writer, const char *key, uint64_t value);
void dump_old_signed(dump_old_writer *writer, const char *key, int64_t value);
void dump_old_hex(dump_old_writer *writer, const char *key, const uint8_t *bytes, size_t count);
void dump_old_text(dump_old_writer *writer, const char *key, const char *bytes, size_t capacity);
void dump_old_string(dump_old_writer *writer, const char *key, core_str_t text);
void dump_old_end(dump_old_writer *writer);
void dump_old_fail(dump_old_writer *writer, dump_old_rc failure);
dump_old_rc dump_old_status(const dump_old_writer *writer);
const void *dump_old_slice_any(dump_old_writer *writer, uint8_t slice, size_t *bytes);
const void *dump_old_slice(dump_old_writer *writer, uint8_t slice, size_t bytes);

void dump_old_calendar(dump_old_writer *writer);
void dump_old_people(dump_old_writer *writer);
void dump_old_reservations(dump_old_writer *writer);
void dump_old_feedback(dump_old_writer *writer);
void dump_old_shifts(dump_old_writer *writer);
void dump_old_contracts(dump_old_writer *writer);
void dump_old_notify(dump_old_writer *writer);
void dump_old_money(dump_old_writer *writer);
void dump_old_cash(dump_old_writer *writer);
void dump_old_pos(dump_old_writer *writer);
void dump_old_bank(dump_old_writer *writer);
void dump_old_invoices(dump_old_writer *writer);
void dump_old_books(dump_old_writer *writer);
void dump_old_monthend(dump_old_writer *writer);
void dump_old_sync(dump_old_writer *writer);

dump_old_rc dump_old_print(dump_old_writer *writer, dump_old_report *report);
size_t dump_old_memory_bytes(void);
dump_old_rc dump_old_run(const dump_old_config *config, dump_old_report *report);
#endif
