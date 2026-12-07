#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/kit.h"

enum {
    ASK_KIND = EV_SCOPE_KINDS + 0,
    REPORT_KIND = EV_SCOPE_KINDS + 1,
    MORE_KIND = EV_SCOPE_KINDS + 2,
    READER_INSTANCE = 0,
    SECOND_INSTANCE = 1,
    BLOB_BYTES = 40,
    ASK_HASHES = 4,
    MISSING_SEED = 200,
    UNSET_BYTES = 99
};

typedef struct blob_ask {
    uint16_t reads;
    uint16_t unnamed;
    uint16_t early;
    uint16_t more;
    unsigned char hashes[ASK_HASHES][EV_BLOB_HASH_BYTES];
} blob_ask;

typedef struct blob_report {
    uint32_t first;
    uint32_t second;
    uint32_t found;
    uint32_t reserved;
} blob_report;

typedef struct blob_more {
    unsigned char hashes[2][EV_BLOB_HASH_BYTES];
} blob_more;

typedef struct blob_store {
    unsigned char buffers[3][BLOB_BYTES];
    uint32_t slots;
    uint32_t next;
    uint32_t calls;
} blob_store;

typedef struct blob_seen {
    const unsigned char *window[ASK_HASHES];
    uint32_t bytes[ASK_HASHES];
    unsigned char first_after[BLOB_BYTES];
    uint32_t first_after_bytes;
    const ev_view *view;
} blob_seen;

static blob_store store;
static blob_seen seen;
static kit_walk walk;
static const unsigned char unnamed_hash[EV_BLOB_HASH_BYTES] = {0xEE, 0xDD};

static const ev_field ask_fields[] = {
    {.name = "reads", .scalar = EV_U16, .offset = offsetof(blob_ask, reads), .count = 1},
    {.name = "unnamed", .scalar = EV_U16, .offset = offsetof(blob_ask, unnamed), .count = 1},
    {.name = "early", .scalar = EV_U16, .offset = offsetof(blob_ask, early), .count = 1},
    {.name = "more", .scalar = EV_U16, .offset = offsetof(blob_ask, more), .count = 1},
    {.name = "hashes", .scalar = EV_U8, .offset = offsetof(blob_ask, hashes), .count = ASK_HASHES * EV_BLOB_HASH_BYTES},
};

static const ev_field report_fields[] = {
    {.name = "first", .scalar = EV_U32, .offset = offsetof(blob_report, first), .count = 1},
    {.name = "second", .scalar = EV_U32, .offset = offsetof(blob_report, second), .count = 1},
    {.name = "found", .scalar = EV_U32, .offset = offsetof(blob_report, found), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .offset = offsetof(blob_report, reserved), .count = 1},
};

static const ev_field more_fields[] = {
    {.name = "hashes", .scalar = EV_U8, .offset = offsetof(blob_more, hashes), .count = 2 * EV_BLOB_HASH_BYTES},
};

static const ev_entry ask_entry = {.name = "read.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(blob_ask), .fields = ask_fields, .field_count = 5};

static const ev_entry report_entry = {.name = "read.report", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY,
                                      .fixed_bytes = sizeof(blob_report), .fields = report_fields,
                                      .field_count = 4};

static const ev_entry more_entry = {.name = "read.more", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(blob_more), .fields = more_fields, .field_count = 1};

static const ev_entry *const blob_entries[] = {&ask_entry, &report_entry, &more_entry};

static const ev_catalog blob_catalog = {.name = "blob.read", .scope = 1, .entries = blob_entries, .entry_count = 3};

static void fill_hash(unsigned char *hash, unsigned char seed) {
    for (uint32_t index = 0; index < EV_BLOB_HASH_BYTES; index++) hash[index] = (unsigned char)(seed + index);
}

static void fill_content(unsigned char *into, const unsigned char *hash) {
    for (uint32_t index = 0; index < BLOB_BYTES; index++) into[index] = (unsigned char)(hash[0] * 3u + index);
}

static const unsigned char *store_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    blob_store *blobs = context;
    unsigned char *buffer = blobs->buffers[blobs->next % blobs->slots];
    blobs->calls++;
    blobs->next++;
    if (hash[0] == MISSING_SEED) return NULL;
    fill_content(buffer, hash);
    *bytes = BLOB_BYTES;
    return buffer;
}

static uint32_t checksum_of(const unsigned char *window, uint32_t bytes) {
    return window == NULL ? 0 : rawfile_crc32c(window, bytes);
}

static void emit_report(ev_out *out, const blob_report *report) {
    unsigned char *place = ev_reserve(out, REPORT_KIND, sizeof *report);
    if (place == NULL) return;
    memcpy(place, report, sizeof *report);
    ev_commit(out);
}

static void read_all(const ev_view *view, const blob_ask *ask) {
    uint32_t bytes = 0;
    for (uint16_t index = 0; index < ASK_HASHES; index++) seen.bytes[index] = UNSET_BYTES;
    for (uint16_t index = 0; index < ask->unnamed; index++) (void)ev_view_blob(view, unnamed_hash, &bytes);
    for (uint16_t index = 0; index < ask->reads && index < ASK_HASHES; index++) {
        seen.window[index] = ev_view_blob(view, ask->hashes[index], &seen.bytes[index]);
    }
}

static void ask_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    blob_ask ask;
    blob_report report = {0};
    unsigned char *place;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    seen.view = view;
    if (ask.early != 0) emit_report(out, &report);
    read_all(view, &ask);
    seen.first_after_bytes = seen.window[0] == NULL ? 0 : seen.bytes[0];
    if (seen.window[0] != NULL) memcpy(seen.first_after, seen.window[0], seen.bytes[0]);
    report.first = checksum_of(seen.window[0], seen.bytes[0]);
    report.second = checksum_of(seen.window[1], seen.bytes[1]);
    report.found = (seen.window[0] != NULL) + (seen.window[1] != NULL);
    emit_report(out, &report);
    if (ask.more == 0) return;
    place = ev_reserve(out, MORE_KIND, sizeof(blob_more));
    if (place == NULL) return;
    memcpy(place, ask.hashes[2], 2 * EV_BLOB_HASH_BYTES);
    ev_commit(out);
}

static void second_on_more(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    blob_more more;
    blob_report report = {0};
    const unsigned char *first;
    const unsigned char *second;
    uint32_t first_bytes = 0;
    uint32_t second_bytes = 0;
    (void)head;
    memcpy(&more, payload, sizeof more);
    first = ev_view_blob(view, more.hashes[0], &first_bytes);
    second = ev_view_blob(view, more.hashes[1], &second_bytes);
    report.first = checksum_of(first, first_bytes);
    report.second = checksum_of(second, second_bytes);
    report.found = (first != NULL) + (second != NULL);
    emit_report(out, &report);
}

static const ev_emit ask_emits[] = {
    {.kind = REPORT_KIND, .most = 2, .entry = &report_entry},
    {.kind = MORE_KIND, .most = 1, .entry = &more_entry},
};

static const ev_emit second_emits[] = {{.kind = REPORT_KIND, .most = 1, .entry = &report_entry}};

static const ev_handler reader_handlers[] = {
    {.kind = ASK_KIND, .least = sizeof(blob_ask), .entry = &ask_entry, .handle = ask_on_ask, .emits = ask_emits,
     .emit_count = 2},
};

static const ev_handler second_handlers[] = {
    {.kind = MORE_KIND, .least = sizeof(blob_more), .entry = &more_entry, .handle = second_on_more,
     .emits = second_emits, .emit_count = 1},
};

static const ev_module reader_module = {.name = "read.reader", .handlers = reader_handlers, .handler_count = 1};

static const ev_module second_module = {.name = "read.second", .handlers = second_handlers, .handler_count = 1};

static const ev_instance blob_instances[] = {{.module = &reader_module}, {.module = &second_module}};

static const ev_subsystem blob_subsystems[] = {
    {.name = "read", .catalog = &blob_catalog, .instances = blob_instances, .instance_count = 2},
};

static const ev_kind_ref blob_inputs[] = {{.kind = ASK_KIND, .entry = &ask_entry}};

static const ev_system blob_system = {.name = "blob", .subsystems = blob_subsystems, .subsystem_count = 1,
                                      .inputs = blob_inputs, .input_count = 1, .step_bytes = LAB_STEP_BYTES,
                                      .inbox_bytes = 4096, .inbox_inputs = 8};

static const ev_system *const blob_systems[] = {&blob_system};

static const ev_application blob_application = {.name = "blob", .systems = blob_systems, .system_count = 1};

static blob_ask ask_of(uint16_t reads, unsigned char seed) {
    blob_ask ask = {.reads = reads};
    for (uint32_t index = 0; index < ASK_HASHES; index++) fill_hash(ask.hashes[index], (unsigned char)(seed + index * 7u));
    return ask;
}

static lab_kit *open_with(uint32_t slots, bool check_states) {
    lab_kit *kit = evstep_kit_open(&blob_application, EVWIRE_STRICT);
    memset(&store, 0, sizeof store);
    memset(&seen, 0, sizeof seen);
    store.slots = slots;
    kit->engine.blobs = store_blob;
    kit->engine.blob_context = &store;
    kit->engine.check_states = check_states;
    return kit;
}

static void put_ask(lab_kit *kit, const blob_ask *ask) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, ask, sizeof *ask);
    kit->input = (evstep_input){.system = LAB_SYSTEM, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = sizeof *ask, .kind = ASK_KIND, .reserved = 0, .seq = KIT_SEQ, .cause = 0,
                                .time_us = kit_time};
}

static ev_step_refused want_windows(void) {
    return expect_want(EV_REFUSED_BLOB_WINDOWS, ASK_KIND, EV_NO_KIND);
}

static void expect_window_bytes(ctest_t *test, const unsigned char *window, const unsigned char *hash) {
    unsigned char expected[BLOB_BYTES];
    fill_content(expected, hash);
    CHECK(test, window != NULL);
    if (window != NULL) CHECK_EQ_MEM(test, window, BLOB_BYTES, expected, BLOB_BYTES);
}

static void t_a_third_read_never_overwrites_the_first_window(ctest_t *test) {
    lab_kit *kit = open_with(2, true);
    blob_ask ask = ask_of(3, 20);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    put_ask(kit, &ask);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, store.calls, 2);
    CHECK_EQ_U64(test, seen.first_after_bytes, BLOB_BYTES);
    expect_window_bytes(test, seen.first_after, ask.hashes[0]);
    CHECK(test, seen.window[2] == NULL);
    CHECK_EQ_U64(test, seen.bytes[2], 0);
}

static void refused_third(ctest_t *test, bool check_states) {
    lab_kit *kit = open_with(3, check_states);
    blob_ask ask = ask_of(3, 40);
    ev_step_refused want = want_windows();
    ask.early = 1;
    put_ask(kit, &ask);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, store.calls, 2);
    CHECK(test, seen.window[0] != seen.window[1]);
    expect_window_bytes(test, seen.window[0], ask.hashes[0]);
    expect_window_bytes(test, seen.window[1], ask.hashes[1]);
    CHECK(test, seen.window[2] == NULL);
    CHECK_EQ_U64(test, seen.bytes[2], 0);
    expect_refusal(test, kit, &want);
}

static void t_a_third_window_in_one_call_is_refused(ctest_t *test) {
    refused_third(test, true);
    refused_third(test, false);
}

static void call_third(ctest_t *test, bool check_states) {
    lab_kit *kit = open_with(3, check_states);
    blob_ask ask = ask_of(3, 60);
    evstep_call_args call = {.system = LAB_SYSTEM, .instance = READER_INSTANCE, .payload = kit->payload};
    put_ask(kit, &ask);
    call.head = kit->input.head;
    CHECK_EQ_I64(test, evstep_call(&kit->engine, &call, &kit->area, &kit->result), EVSTEP_REFUSED);
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, kit->result.instance, READER_INSTANCE);
    CHECK_EQ_U64(test, kit->result.kind, ASK_KIND);
    CHECK_EQ_U64(test, kit->result.emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, kit->result.at_seq, KIT_SEQ);
    CHECK_EQ_U64(test, kit->result.records, 0);
    CHECK_EQ_U64(test, kit->area.used, 0);
    CHECK_EQ_U64(test, store.calls, 2);
    CHECK(test, kit_zero_from(kit, 0) && kit_guards_hold(kit));
}

static void t_a_third_window_through_evstep_call_is_refused(ctest_t *test) {
    call_third(test, true);
    call_third(test, false);
}

static void run_counted(ctest_t *test, uint16_t unnamed, uint16_t reads, unsigned char first_seed) {
    lab_kit *kit = open_with(2, true);
    blob_ask ask = ask_of(reads, first_seed);
    ask.unnamed = unnamed;
    put_ask(kit, &ask);
    CHECK_EQ_I64(test, kit_run(kit), reads > EVSTEP_BLOB_WINDOWS ? EVSTEP_REFUSED : EVSTEP_DONE);
    CHECK_EQ_U64(test, store.calls, EVSTEP_BLOB_WINDOWS);
    CHECK_EQ_I64(test, kit->result.reason, reads > EVSTEP_BLOB_WINDOWS ? EV_REFUSED_BLOB_WINDOWS : EV_REFUSED_NONE);
}

static void t_an_unnamed_hash_is_not_counted_and_a_missing_blob_is(ctest_t *test) {
    run_counted(test, 5, 2, 70);
    run_counted(test, 2, 3, 70);
    run_counted(test, 0, 3, MISSING_SEED);
}

static void t_two_windows_in_one_call_hold_their_own_bytes(ctest_t *test) {
    lab_kit *kit = open_with(2, true);
    blob_ask ask = ask_of(2, 90);
    blob_report report;
    unsigned char content[BLOB_BYTES];
    put_ask(kit, &ask);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    expect_done(test, kit, 2);
    CHECK(test, kit_walk_area(kit, &walk));
    memcpy(&report, walk.records[1].payload, sizeof report);
    fill_content(content, ask.hashes[0]);
    CHECK_EQ_U64(test, report.first, rawfile_crc32c(content, BLOB_BYTES));
    fill_content(content, ask.hashes[1]);
    CHECK_EQ_U64(test, report.second, rawfile_crc32c(content, BLOB_BYTES));
    CHECK_EQ_U64(test, report.found, 2);
    CHECK_EQ_U64(test, store.calls, 2);
}

static void t_a_window_does_not_outlive_its_call(ctest_t *test) {
    lab_kit *kit = open_with(2, true);
    blob_ask ask = ask_of(2, 110);
    blob_report report;
    unsigned char content[BLOB_BYTES];
    uint32_t bytes = UNSET_BYTES;
    ask.more = 1;
    put_ask(kit, &ask);
    CHECK_EQ_I64(test, kit_run(kit), EVSTEP_DONE);
    expect_done(test, kit, 4);
    CHECK(test, kit_walk_area(kit, &walk));
    memcpy(&report, walk.records[3].payload, sizeof report);
    fill_content(content, ask.hashes[2]);
    CHECK_EQ_U64(test, report.first, rawfile_crc32c(content, BLOB_BYTES));
    CHECK_EQ_U64(test, report.found, 2);
    CHECK_EQ_U64(test, store.calls, 4);
    CHECK(test, seen.view != NULL && ev_view_blob(seen.view, ask.hashes[0], &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, store.calls, 4);
}

CTEST_SUITE("evstep_blob",
            {"a_third_read_never_overwrites_the_first_window", t_a_third_read_never_overwrites_the_first_window},
            {"a_third_window_in_one_call_is_refused", t_a_third_window_in_one_call_is_refused},
            {"a_third_window_through_evstep_call_is_refused", t_a_third_window_through_evstep_call_is_refused},
            {"an_unnamed_hash_is_not_counted_and_a_missing_blob_is", t_an_unnamed_hash_is_not_counted_and_a_missing_blob_is},
            {"two_windows_in_one_call_hold_their_own_bytes", t_two_windows_in_one_call_hold_their_own_bytes},
            {"a_window_does_not_outlive_its_call", t_a_window_does_not_outlive_its_call})
