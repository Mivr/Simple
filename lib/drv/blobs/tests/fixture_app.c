#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/tests/fixture.h"

scribe_state fx_scribe[FIXTURE_SYSTEMS];
ledger_state fx_ledger;
uint32_t fx_bad_answers;
unsigned char fx_stored_hashes[FIXTURE_STORED_KEPT][IO_HASH_BYTES];
uint32_t fx_stored_count;

static const ev_field write_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(fixture_write, starts), .count = 1},
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(fixture_write, stream), .count = 1},
    {.name = "seed", .scalar = EV_U64, .offset = offsetof(fixture_write, seed), .count = 1},
    {.name = "parts", .scalar = EV_U32, .offset = offsetof(fixture_write, parts), .count = 1, .bounded = true, .low = 0,
     .high = FIXTURE_WRITE_PARTS},
    {.name = "part_bytes", .scalar = EV_U32, .offset = offsetof(fixture_write, part_bytes), .count = 1, .bounded = true,
     .low = 1, .high = IO_BLOB_PART_MAX},
};

static const ev_field seen_fields[] = {
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(fixture_seen, stream), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(fixture_seen, bytes), .count = 1},
    {.name = "sum", .scalar = EV_U64, .offset = offsetof(fixture_seen, sum), .count = 1},
    {.name = "found", .scalar = EV_U32, .offset = offsetof(fixture_seen, found), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(fixture_seen, reserved), .count = 1},
};

static const ev_entry write_entry = {.name = "scribe.write", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(fixture_write), .fields = write_fields, .field_count = 5};
static const ev_entry seen_entry = {.name = "scribe.seen", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(fixture_seen), .fields = seen_fields, .field_count = 5};

static const ev_entry *const scribe_entries[] = {&io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry,
                                                 &write_entry, &seen_entry};
static const ev_catalog *const scribe_libraries[] = {&io_library};
static const ev_catalog ink_catalog = {.name = "ink.scribe", .scope = 1, .entries = scribe_entries, .entry_count = 5,
                                       .libraries = scribe_libraries, .library_count = 1};
static const ev_entry *const ledger_entries[] = {&io_blob_part_entry, &io_blob_close_entry, &io_blob_stored_entry};
static const ev_catalog ledger_catalog = {.name = "ink.ledger", .scope = 2, .entries = ledger_entries,
                                          .entry_count = 3, .libraries = scribe_libraries, .library_count = 1};
static const ev_catalog pad_catalog = {.name = "pad.scribe", .scope = 1, .entries = scribe_entries, .entry_count = 5,
                                       .libraries = scribe_libraries, .library_count = 1};

static void emit_part(ev_out *out, const fixture_write *write, uint32_t index) {
    io_blob_part part = {.starts = write->starts, .stream = write->stream, .index = index, .bytes = write->part_bytes};
    unsigned char *bytes;
    if (part.bytes == 0 || part.bytes > IO_BLOB_PART_MAX) return;
    bytes = ev_reserve(out, KIND_PART, IO_BLOB_PART_BYTES + part.bytes);
    if (bytes == NULL) return;
    memcpy(bytes, &part, sizeof part);
    fx_content(write->seed, (uint64_t)index * part.bytes, part.bytes, bytes + sizeof part);
    ev_commit(out);
}

static void scribe_on_write(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    fixture_write write;
    io_blob_close close;
    unsigned char *bytes;
    (void)view;
    (void)head;
    memcpy(&write, payload, sizeof write);
    for (uint32_t index = 0; index < write.parts && index < FIXTURE_WRITE_PARTS; index++) emit_part(out, &write, index);
    close = (io_blob_close){.starts = write.starts, .stream = write.stream, .parts = write.parts,
                            .bytes = (uint64_t)write.parts * write.part_bytes};
    bytes = ev_reserve(out, KIND_CLOSE, sizeof close);
    if (bytes == NULL) return;
    memcpy(bytes, &close, sizeof close);
    ev_commit(out);
}

static void scribe_on_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    io_blob_stored stored;
    fixture_seen seen;
    uint32_t bytes = 0;
    const unsigned char *window;
    unsigned char *reserved;
    (void)head;
    memcpy(&stored, payload, sizeof stored);
    window = stored.outcome == IO_STORED_OK ? ev_view_blob(view, stored.hash, &bytes) : NULL;
    seen = (fixture_seen){.stream = stored.stream, .bytes = bytes, .found = window != NULL ? 1u : 0u};
    for (uint32_t index = 0; window != NULL && index < bytes; index++) seen.sum += window[index];
    reserved = ev_reserve(out, KIND_SEEN, sizeof seen);
    if (reserved == NULL) return;
    memcpy(reserved, &seen, sizeof seen);
    ev_commit(out);
}

static bool answer_sound(const io_blob_stored *stored) {
    static const uint8_t no_hash[IO_HASH_BYTES] = {0};
    if (stored->outcome == IO_STORED_OK) return stored->source == IO_SOURCE_DRIVER || stored->source == IO_SOURCE_PARTS;
    if (stored->outcome > IO_STORED_EXPIRED || stored->source != IO_SOURCE_PARTS) return false;
    return memcmp(stored->hash, no_hash, IO_HASH_BYTES) == 0;
}

static void keep_answer(const io_blob_stored *stored) {
    if (!answer_sound(stored)) fx_bad_answers++;
    if (stored->outcome != IO_STORED_OK) return;
    memcpy(fx_stored_hashes[fx_stored_count % FIXTURE_STORED_KEPT], stored->hash, IO_HASH_BYTES);
    fx_stored_count++;
}

static void fold_stored(scribe_state *scribe, const unsigned char *payload) {
    io_blob_stored stored;
    memcpy(&stored, payload, sizeof stored);
    scribe->stored += stored.outcome == IO_STORED_OK ? 1u : 0u;
    scribe->failed += stored.outcome == IO_STORED_OK ? 0u : 1u;
    scribe->last_stored = stored;
    if (scribe->waiting != 0 && stored.stream == scribe->waiting_stream) {
        scribe->waiting = 0;
        scribe->answered++;
    }
    keep_answer(&stored);
}

static void fold_write(scribe_state *scribe, const unsigned char *payload) {
    fixture_write write;
    memcpy(&write, payload, sizeof write);
    scribe->writes++;
    scribe->waiting = 1;
    scribe->waiting_stream = write.stream;
}

static void scribe_fold(void *state, const ev_head *head, const unsigned char *payload) {
    scribe_state *scribe = state;
    if (head->kind == EV_KIND_STARTED) {
        scribe->starts++;
        scribe->ended_at_start += scribe->waiting;
        scribe->waiting = 0;
    }
    if (head->kind == KIND_WRITE) fold_write(scribe, payload);
    if (head->kind == KIND_STORED) fold_stored(scribe, payload);
    if (head->kind == KIND_SEEN) {
        scribe->seen++;
        memcpy(&scribe->last_seen, payload, sizeof scribe->last_seen);
    }
}

static const ev_emit write_emits[] = {
    {.kind = KIND_PART, .most = FIXTURE_WRITE_PARTS, .entry = &io_blob_part_entry},
    {.kind = KIND_CLOSE, .most = 1, .entry = &io_blob_close_entry},
};

static const ev_emit stored_emits[] = {{.kind = KIND_SEEN, .most = 1, .entry = &seen_entry}};

static const ev_handler scribe_handlers[] = {
    {.kind = KIND_WRITE, .least = sizeof(fixture_write), .entry = &write_entry, .handle = scribe_on_write,
     .emits = write_emits, .emit_count = 2},
    {.kind = KIND_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .handle = scribe_on_stored,
     .emits = stored_emits, .emit_count = 1},
};

static const ev_fold scribe_folds[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = scribe_fold},
    {.kind = KIND_WRITE, .least = sizeof(fixture_write), .entry = &write_entry, .fold = scribe_fold},
    {.kind = KIND_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = scribe_fold},
    {.kind = KIND_SEEN, .least = sizeof(fixture_seen), .entry = &seen_entry, .fold = scribe_fold},
};

static const ev_selector scribe_selectors[] = {
    {.name = "scribe.book", .offset = 0, .bytes = sizeof(scribe_state), .folds = scribe_folds, .fold_count = 4},
};

static const ev_module scribe_module = {.name = "scribe.keeper", .handlers = scribe_handlers, .handler_count = 2,
                                        .selectors = scribe_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(scribe_state)};

static const ev_instance ink_instances[] = {
    {.module = &scribe_module, .state = &fx_scribe[INK], .state_bytes = sizeof(scribe_state)}};
static const ev_instance pad_instances[] = {
    {.module = &scribe_module, .state = &fx_scribe[PAD], .state_bytes = sizeof(scribe_state)}};

static void ledger_fold(void *state, const ev_head *head, const unsigned char *payload) {
    ledger_state *ledger = state;
    (void)head;
    memcpy(&ledger->last_stored, payload, sizeof ledger->last_stored);
    ledger->answers++;
    keep_answer(&ledger->last_stored);
}

static const ev_fold ledger_folds[] = {
    {.kind = OTHER_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = ledger_fold},
};

static const ev_selector ledger_selectors[] = {
    {.name = "ledger.book", .offset = 0, .bytes = sizeof(ledger_state), .folds = ledger_folds, .fold_count = 1},
};

static const ev_module ledger_module = {.name = "ledger.keeper", .selectors = ledger_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(ledger_state)};

static const ev_instance ledger_instances[] = {
    {.module = &ledger_module, .state = &fx_ledger, .state_bytes = sizeof(ledger_state)}};

static const ev_subsystem ink_subsystems[] = {
    {.name = "scribe", .catalog = &ink_catalog, .instances = ink_instances, .instance_count = 1},
    {.name = "ledger", .catalog = &ledger_catalog, .instances = ledger_instances, .instance_count = 1}};
static const ev_subsystem pad_subsystems[] = {
    {.name = "scribe", .catalog = &pad_catalog, .instances = pad_instances, .instance_count = 1}};

static const ev_kind_ref scribe_inputs[] = {{.kind = KIND_WRITE, .entry = &write_entry},
                                            {.kind = KIND_STORED, .entry = &io_blob_stored_entry}};
static const ev_kind_ref ink_inputs[] = {{.kind = KIND_WRITE, .entry = &write_entry},
                                         {.kind = KIND_STORED, .entry = &io_blob_stored_entry},
                                         {.kind = OTHER_STORED, .entry = &io_blob_stored_entry}};
static const ev_kind_ref scribe_outlets[] = {{.kind = KIND_PART, .entry = &io_blob_part_entry},
                                             {.kind = KIND_CLOSE, .entry = &io_blob_close_entry}};

static const ev_system ink_system = {
    .name = "ink", .subsystems = ink_subsystems, .subsystem_count = 2, .inputs = ink_inputs, .input_count = 3,
    .outlets = scribe_outlets, .outlet_count = 2, .step_bytes = FIXTURE_STEP_BYTES,
    .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = INK_INBOX_INPUTS};

static const ev_system pad_system = {
    .name = "pad", .subsystems = pad_subsystems, .subsystem_count = 1, .inputs = scribe_inputs, .input_count = 2,
    .outlets = scribe_outlets, .outlet_count = 2, .step_bytes = FIXTURE_STEP_BYTES,
    .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = PAD_INBOX_INPUTS};

static const ev_system *const fixture_systems[] = {&ink_system, &pad_system};

const ev_application fixture_application = {.name = "blobs", .systems = fixture_systems,
                                            .system_count = FIXTURE_SYSTEMS};

void fixture_reset_states(void) {
    memset(fx_scribe, 0, sizeof fx_scribe);
    memset(&fx_ledger, 0, sizeof fx_ledger);
    for (uint32_t index = 0; index < FIXTURE_STORED_KEPT; index++) memset(fx_stored_hashes[index], 0, sizeof fx_stored_hashes[index]);
    fx_stored_count = 0;
    fx_bad_answers = 0;
}
