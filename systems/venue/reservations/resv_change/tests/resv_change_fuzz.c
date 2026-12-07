#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/reservations/resv_change/tests/resv_change_direct.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 8, STEP_MAX = 2, KIND_AT = 16, LENGTHS_AT = 18 };

typedef struct before_step {
    uint32_t last_change;
    uint32_t rejected;
    uint32_t used;
    uint32_t records;
} before_step;

static resv_book final_state;

static void require(bool holds) {
    if (!holds) abort();
}

static bool prepare(void) {
    if (!resv_change_bench_open()) return false;
    return bench_add_event(1, BENCH_EVENT_START, BENCH_EVENT_END) &&
           bench_add_event(2, BENCH_NOW - 90000, BENCH_NOW - 3600) && bench_add_draft_event(3) &&
           bench_add_event(4, BENCH_NOW - 10, BENCH_NOW + 10) &&
           bench_add_event(5, BENCH_NOW - 100, BENCH_NOW);
}

static bool reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = resv_change_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (!prepare()) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    return evtest_kit_refold(kit) == EVTEST_OK;
}

static uint32_t blob_size(const resv_book *book, uint32_t offset) {
    uint32_t size = RESV_BLOB_HEADER;
    for (uint32_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        const uint8_t *place = book->pool + offset + LENGTHS_AT + 2u * field;
        size += (uint32_t)place[0] | ((uint32_t)place[1] << 8);
    }
    return size;
}

static void check_pool(const resv_book *book) {
    uint32_t offset = 0;
    uint32_t blobs = 0;
    require(book->used <= RESV_POOL_BYTES);
    while (offset < book->used) {
        uint32_t size;
        require(book->used - offset >= RESV_BLOB_HEADER);
        size = blob_size(book, offset);
        require(size > RESV_BLOB_HEADER && size <= book->used - offset);
        require(book->pool[offset + KIND_AT] == RESV_OWNER_RECORD || book->pool[offset + KIND_AT] == RESV_OWNER_CHANGE);
        offset += size;
        blobs++;
    }
    require(blobs == book->n_blobs);
}

static void fold_plain(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = resv_change_bench_seconds(BENCH_NOW), .stored = true};
    require(evtest_kit_fold(resv_change_bench_kit(), &event) == EVTEST_OK);
}

static void fold_core(uint8_t index, unsigned event, const char *table, uint8_t status) {
    reservations_core core = {.created_utc = BENCH_NOW, .updated_utc = BENCH_NOW, .arrival_min = 1290, .party = 4,
                              .status = status, .lang = {'e', 'n'}};
    fuzz_id(index, core.reservation);
    resv_change_bench_event_id(core.event, event);
    bench_table(core.table, table);
    fold_plain(RESERVATIONS_SET, &core, sizeof core);
}

static void fold_change(uint32_t change, uint8_t kind, uint8_t index) {
    reservations_requested made = {.change = change, .kind = kind, .fields = RESERVATIONS_CHANGE_FIELDS_ALL, .party = 3};
    fuzz_id(index, made.resv);
    resv_change_bench_event_id(made.event, 1);
    bench_table(made.table, "booth-9");
    memcpy(made.lang, "en", 2);
    fold_plain(RESERVATIONS_REQUESTED, &made, sizeof made);
}

static void preset_book(const resv_book *book) {
    require(evtest_kit_preset(resv_change_bench_kit(), "reservations.book", book, sizeof *book) == EVTEST_OK);
}

static void prelude_counts(uint8_t selector) {
    memcpy(&final_state, resv_change_bench_book(), sizeof final_state);
    if (selector == 3) final_state.n_records = RESV_RECORDS_CAP - 1u;
    if (selector == 4) final_state.n_records = UINT32_MAX;
    if (selector == 5) {
        for (size_t index = 0; index < RESV_ENTRIES_CAP; index++) {
            final_state.entries[index].state = RESV_ENTRY_APPLIED;
            final_state.entries[index].request.change = selector == 5 ? 0u : (uint32_t)index;
        }
    }
    preset_book(&final_state);
}

static void fuzz_failed(uint32_t change) {
    reservations_outcome outcome = {.change = change};
    fold_plain(RESERVATIONS_FAILED, &outcome, sizeof outcome);
}

static void prelude(uint8_t selector) {
    if (selector == 1) {
        fold_change(1, RESERVATIONS_KIND_BOOK, 3);
        fuzz_failed(1);
    } else if (selector == 2) {
        fold_change(UINT32_MAX, RESERVATIONS_KIND_UPDATE, 2);
    } else if (selector >= 3 && selector <= 5) {
        prelude_counts(selector);
    } else if (selector == 6) {
        fold_core(2, 1, "booth-1", RESERVATIONS_STATUS_CANCELLED);
        fold_core(3, 1, "booth-1", RESERVATIONS_STATUS_ACTIVE);
    }
}

static void fold_stored(const uint8_t *seed) {
    fuzz_record record = resv_change_fuzz_fold_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = resv_change_fuzz_payload, .stored = true};
    evtest_rc result;
    event.time_us = resv_change_fuzz_time(seed[9], resv_change_fuzz_u64(seed + 8));
    result = evtest_kit_fold(resv_change_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void check_refused(const fuzz_ask *ask, const fuzz_decision *decision, const before_step *before) {
    reservations_rejected rejected = resv_change_bench_rejected(0);
    reservations_answered answered = bench_answered(1);
    require(resv_change_bench_outputs() == 2 && resv_change_bench_kind(0) == RESERVATIONS_REJECTED);
    require(rejected.reason == decision->reason && rejected.command == RESERVATIONS_COMMAND_REQUEST);
    require(rejected.field == decision->field && rejected.change == 0);
    require(memcmp(rejected.reservation, ask->resv, 16) == 0);
    require(answered.outcome == RESERVATIONS_OUTCOME_REFUSED && answered.reason == decision->reason);
    require(answered.field == decision->field && answered.change == 0);
    if (decision->reason == RESERVATIONS_REJECT_TABLE_TAKEN) require(memcmp(answered.table, decision->table, 16) == 0);
    require(resv_change_bench_book()->n_rejected == (before->rejected < UINT32_MAX ? before->rejected + 1u : UINT32_MAX));
    require(resv_change_bench_book()->last_change == before->last_change && resv_change_bench_book()->used == before->used);
    require(resv_change_bench_book()->n_records == before->records);
}

static void check_requested(const fuzz_ask *ask, const fuzz_decision *decision) {
    uint32_t first = decision->forget == 0 ? 0u : 1u;
    reservations_requested made = bench_requested(first);
    reservations_answered answered = bench_answered(first + 1u);
    const resv_entry *entry = resv_entry_of(resv_change_bench_book(), decision->change);
    require(resv_change_bench_outputs() == first + 2u);
    if (first == 1u) require(resv_change_bench_kind(0) == RESERVATIONS_CHANGE_FORGOTTEN && bench_forgotten(0) == decision->forget);
    require(made.change == decision->change && made.fields == ask->fields && made.person == BENCH_PERSON);
    require(answered.outcome == RESERVATIONS_OUTCOME_REQUESTED && answered.change == decision->change);
    require(memcmp(answered.reservation, made.resv, 16) == 0);
    require(entry != NULL && entry->state == RESV_ENTRY_WAITING && entry->request.kind == made.kind);
    require(resv_change_bench_book()->last_change == decision->change);
    if (first == 1u) require(resv_entry_of(resv_change_bench_book(), decision->forget) == NULL);
}

static void check_outputs(const fuzz_ask *ask, const fuzz_decision *decision, const before_step *before) {
    if (!ask->call_holds) {
        require(resv_change_bench_outputs() == 0);
        return;
    }
    require(resv_change_bench_kind(resv_change_bench_outputs() - 1u) == RESERVATIONS_ANSWERED);
    if (decision->reason != 0) check_refused(ask, decision, before);
    else check_requested(ask, decision);
}

static void check_direct(const fuzz_ask *ask, const fuzz_decision *decision, const direct_sink *sink) {
    uint32_t first = decision->forget == 0 ? 0u : 1u;
    uint32_t last;
    if (!ask->call_holds) {
        require(sink->commits == 0);
        return;
    }
    last = sink->commits - 1u;
    require(sink->commits >= 2u && sink->kinds[last] == RESERVATIONS_ANSWERED);
    if (decision->reason != 0) {
        require(sink->commits == 2u && sink->kinds[0] == RESERVATIONS_REJECTED);
        require(sink->bytes[0][offsetof(reservations_rejected, reason)] == decision->reason);
        require(sink->bytes[1][offsetof(reservations_answered, reason)] == decision->reason);
        require(sink->bytes[1][offsetof(reservations_answered, field)] == decision->field);
        return;
    }
    require(sink->commits == first + 2u && sink->kinds[first] == RESERVATIONS_REQUESTED);
    require(sink->kinds[0] == (first == 1u ? RESERVATIONS_CHANGE_FORGOTTEN : RESERVATIONS_REQUESTED));
}

static void deliver_direct(const fuzz_ask *ask, const fuzz_record *record, const fuzz_decision *decision) {
    static direct_sink sink;
    direct_call call = {.kind = record->kind, .payload = resv_change_fuzz_payload, .payload_bytes = record->len,
                        .tail = ask->tail, .tail_bytes = 0, .time_us = ask->time_us};
    uint32_t tail_bytes = 0;
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) tail_bytes += ask->lengths[field];
    call.tail_bytes = tail_bytes;
    call.payload_bytes = record->len - tail_bytes;
    resv_change_direct_run(&call, &sink);
    check_direct(ask, decision, &sink);
}

static void deliver(const uint8_t *seed) {
    fuzz_ask ask;
    fuzz_record record = resv_change_fuzz_step_record(seed, &ask);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = resv_change_fuzz_payload, .stored = seed[0] >= 128,
                          .time_us = ask.time_us};
    fuzz_decision decision = fuzz_decide(&ask, resv_change_bench_book(), resv_change_bench_calendar());
    before_step before = {.last_change = resv_change_bench_book()->last_change, .rejected = resv_change_bench_book()->n_rejected,
                         .used = resv_change_bench_book()->used, .records = resv_change_bench_book()->n_records};
    evtest_rc result;
    if (seed[0] % 4u != 0u) {
        deliver_direct(&ask, &record, &decision);
        return;
    }
    result = evtest_kit_step(resv_change_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) check_outputs(&ask, &decision, &before);
    check_pool(resv_change_bench_book());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size / FUZZ_OP_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    require(reset());
    if (size > 1) prelude(data[1] % 16u);
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + index * FUZZ_OP_BYTES;
        if (index < stored) fold_stored(seed);
        else deliver(seed);
    }
    if (size == 0 || data[0] % 4u != 0u) return 0;
    memcpy(&final_state, resv_change_bench_book(), sizeof final_state);
    require(evtest_kit_refold(resv_change_bench_kit()) == EVTEST_OK);
    require(memcmp(&final_state, resv_change_bench_book(), sizeof final_state) == 0);
    return 0;
}
