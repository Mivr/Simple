#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

enum {
    STORE_BINDINGS = 8,
    STORE_LINE_BYTES = 128,
    DESK_RECEIVED = EV_SCOPE_KINDS + 0,
    DESK_REFUSED = EV_SCOPE_KINDS + 1,
    DESK_CLOSED = EV_SCOPE_KINDS + 2,
    DESK_REQUEST = EV_SCOPE_KINDS + 3,
    DESK_ANSWERED = EV_SCOPE_KINDS + 4,
    DESK_STORED = EV_SCOPE_KINDS + 5,
    TRAY_PART = 2 * EV_SCOPE_KINDS + 0,
    TRAY_STORED = 2 * EV_SCOPE_KINDS + 1,
    TRAY_REQUEST = 2 * EV_SCOPE_KINDS + 2,
    TRAY_ANSWERED = 2 * EV_SCOPE_KINDS + 3,
    SHELF_PART = 3 * EV_SCOPE_KINDS + 0,
    SHELF_CLOSE = 3 * EV_SCOPE_KINDS + 1,
    SHELF_STORED = 3 * EV_SCOPE_KINDS + 2,
    SHELF_REQUEST = 3 * EV_SCOPE_KINDS + 3,
    SHELF_ANSWERED = 3 * EV_SCOPE_KINDS + 4,
    BARE_REQUEST = 4 * EV_SCOPE_KINDS + 0,
    BARE_ANSWERED = 4 * EV_SCOPE_KINDS + 1,
    BIN_CLOSE = 5 * EV_SCOPE_KINDS + 0,
    BIN_STORED = 5 * EV_SCOPE_KINDS + 1
};

static const ev_entry *const desk_entries[] = {&http_received_entry,   &http_refused_entry,     &http_closed_entry,
                                               &outcall_request_entry, &outcall_answered_entry, &io_blob_stored_entry};
static const ev_entry *const tray_entries[] = {&io_blob_part_entry, &io_blob_stored_entry, &outcall_request_entry,
                                               &outcall_answered_entry};
static const ev_entry *const shelf_entries[] = {&io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry,
                                                &outcall_request_entry, &outcall_answered_entry};
static const ev_entry *const bare_entries[] = {&outcall_request_entry, &outcall_answered_entry};
static const ev_entry *const bin_entries[] = {&io_blob_close_entry, &io_blob_stored_entry};
static const ev_catalog desk_catalog = {.name = "front.desk", .scope = 1, .entries = desk_entries, .entry_count = 6};
static const ev_catalog tray_catalog = {.name = "front.tray", .scope = 2, .entries = tray_entries, .entry_count = 4};
static const ev_catalog shelf_catalog = {.name = "front.shelf", .scope = 3, .entries = shelf_entries, .entry_count = 5};
static const ev_catalog bare_catalog = {.name = "front.bare", .scope = 4, .entries = bare_entries, .entry_count = 2};
static const ev_catalog bin_catalog = {.name = "front.bin", .scope = 5, .entries = bin_entries, .entry_count = 2};
static const ev_subsystem front_parts[] = {{.name = "desk", .catalog = &desk_catalog},
                                           {.name = "tray", .catalog = &tray_catalog},
                                           {.name = "shelf", .catalog = &shelf_catalog},
                                           {.name = "bare", .catalog = &bare_catalog},
                                           {.name = "bin", .catalog = &bin_catalog}};
static const ev_kind_ref front_inputs[] = {{.kind = DESK_RECEIVED, .entry = &http_received_entry},
                                           {.kind = DESK_REFUSED, .entry = &http_refused_entry},
                                           {.kind = DESK_CLOSED, .entry = &http_closed_entry}};
static const ev_system front_system = {.name = "front", .subsystems = front_parts, .subsystem_count = 5,
                                       .inputs = front_inputs, .input_count = 3};
static const ev_system *const systems[] = {&front_system};
static const ev_application application = {.name = "storedemo", .systems = systems, .system_count = 1};
static const evhost_config hosting = {.application = &application};

static root_memory memory;
static root_world world;
static root_binding given[STORE_BINDINGS];
static root_config config = {.host = &hosting, .program = "store", .bindings = given};
static char said[STORE_LINE_BYTES];

static void say(void *context, bool error, core_str_t line) {
    (void)context;
    (void)error;
    memset(said, 0, sizeof said);
    if (line.len < sizeof said) memcpy(said, line.ptr, line.len);
}

static void begin(void) {
    memset(&memory.wiring, 0, sizeof memory.wiring);
    memset(given, 0, sizeof given);
    memset(said, 0, sizeof said);
    world.say = say;
    config.binding_count = 0;
}

static void call(uint16_t kind, uint16_t reply) {
    given[config.binding_count] = (root_binding){.kind = kind, .reply = reply, .driver = ROOT_DRIVER_HTTPS};
    config.binding_count++;
}

static void store(uint16_t kind, uint16_t reply) {
    given[config.binding_count] = (root_binding){.kind = kind, .reply = reply, .driver = ROOT_DRIVER_BLOBS};
    config.binding_count++;
}

static int32_t wire(void) {
    root_job job = {.world = &world, .memory = &memory, .config = &config};
    return root_wire(&job);
}

static bool misfit_said(uint16_t kind) {
    char expected[STORE_LINE_BYTES];
    int written = snprintf(expected, sizeof expected, "store: the binding 0 %u does not fit the application", kind);
    return written > 0 && strcmp(said, expected) == 0;
}

static bool row_is(const blobs_kinds *row, uint16_t part, uint16_t close, uint16_t stored) {
    return row->system == 0 && row->part_kind == part && row->close_kind == close && row->stored_kind == stored;
}

static void t_a_call_binding_needs_only_blob_stored(ctest_t *test) {
    const root_wiring *wiring = &memory.wiring;
    begin();
    call(DESK_REQUEST, DESK_ANSWERED);
    CHECK_EQ_I64(test, wire(), ROOT_GOING);
    CHECK_EQ_U64(test, wiring->call_count, 1);
    CHECK_EQ_U64(test, wiring->calls[0].answered_kind, DESK_ANSWERED);
    CHECK_EQ_U64(test, wiring->calls[0].stored_kind, DESK_STORED);
    CHECK_EQ_U64(test, wiring->store_count, 1);
    CHECK(test, wiring->stores[0].stored_only);
    CHECK(test, row_is(&wiring->stores[0], 0, 0, DESK_STORED));
    CHECK_EQ_U64(test, wiring->binding_count, 1);
    CHECK_EQ_U64(test, wiring->bindings[0].driver, ROOT_SLOT_HTTPS);
    begin();
    call(TRAY_REQUEST, TRAY_ANSWERED);
    CHECK_EQ_I64(test, wire(), ROOT_GOING);
    CHECK(test, wiring->stores[0].stored_only);
    CHECK(test, row_is(&wiring->stores[0], 0, 0, TRAY_STORED));
    begin();
    call(BARE_REQUEST, BARE_ANSWERED);
    CHECK_EQ_I64(test, wire(), ROOT_EXIT_FAILED);
    CHECK(test, misfit_said(BARE_REQUEST));
    CHECK_EQ_U64(test, wiring->store_count, 0);
    CHECK_EQ_U64(test, wiring->call_count, 0);
}

static void t_a_store_binding_still_needs_part_and_close(ctest_t *test) {
    const root_wiring *wiring = &memory.wiring;
    begin();
    store(TRAY_PART, TRAY_STORED);
    CHECK_EQ_I64(test, wire(), ROOT_EXIT_FAILED);
    CHECK(test, misfit_said(TRAY_PART));
    CHECK_EQ_U64(test, wiring->store_count, 0);
    begin();
    store(BIN_CLOSE, BIN_STORED);
    CHECK_EQ_I64(test, wire(), ROOT_EXIT_FAILED);
    CHECK(test, misfit_said(BIN_CLOSE));
    CHECK_EQ_U64(test, wiring->store_count, 0);
    begin();
    store(SHELF_PART, SHELF_STORED);
    store(SHELF_CLOSE, SHELF_STORED);
    CHECK_EQ_I64(test, wire(), ROOT_GOING);
    CHECK_EQ_U64(test, wiring->store_count, 1);
    CHECK(test, !wiring->stores[0].stored_only);
    CHECK(test, row_is(&wiring->stores[0], SHELF_PART, SHELF_CLOSE, SHELF_STORED));
    CHECK_EQ_U64(test, wiring->binding_count, 2);
    CHECK_EQ_U64(test, wiring->bindings[1].driver, ROOT_SLOT_BLOBS);
}

static void t_a_store_binding_after_a_call_writes_the_row(ctest_t *test) {
    const root_wiring *wiring = &memory.wiring;
    begin();
    call(SHELF_REQUEST, SHELF_ANSWERED);
    store(SHELF_PART, SHELF_STORED);
    call(SHELF_REQUEST, SHELF_ANSWERED);
    CHECK_EQ_I64(test, wire(), ROOT_GOING);
    CHECK_EQ_U64(test, wiring->store_count, 1);
    CHECK(test, !wiring->stores[0].stored_only);
    CHECK(test, row_is(&wiring->stores[0], SHELF_PART, SHELF_CLOSE, SHELF_STORED));
    CHECK_EQ_U64(test, wiring->call_count, 2);
    begin();
    call(DESK_REQUEST, DESK_ANSWERED);
    store(SHELF_CLOSE, SHELF_STORED);
    CHECK_EQ_I64(test, wire(), ROOT_GOING);
    CHECK_EQ_U64(test, wiring->store_count, 2);
    CHECK(test, wiring->stores[0].stored_only);
    CHECK(test, !wiring->stores[1].stored_only);
}

CTEST_SUITE("root_store",
            {"a_call_binding_needs_only_blob_stored", t_a_call_binding_needs_only_blob_stored},
            {"a_store_binding_still_needs_part_and_close", t_a_store_binding_still_needs_part_and_close},
            {"a_store_binding_after_a_call_writes_the_row", t_a_store_binding_after_a_call_writes_the_row})
