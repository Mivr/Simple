#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/reservations/resv/tests/resv_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, STEP_MAX = 4, KIND_AT = 16, LENGTHS_AT = 18, LIST_CAP = 8 };

typedef struct model {
    bool present[FUZZ_IDS];
    uint8_t state[FUZZ_CHANGES];
    uint8_t kind[FUZZ_CHANGES];
    uint8_t resv[FUZZ_CHANGES];
} model;

static model expected;
static resv_book before;
static resv_view_row rows[LIST_CAP];
static uint8_t ids[LIST_CAP][16];
static const resv_entry *history[LIST_CAP];

static void require(bool holds) {
    if (!holds) abort();
}

static void model_requested(const reservations_requested *made) {
    uint8_t slot = fuzz_change_index(made->change);
    if (made->change == 0 || slot >= FUZZ_CHANGES) return;
    expected.state[slot] = RESV_ENTRY_WAITING;
    expected.kind[slot] = made->kind;
    expected.resv[slot] = fuzz_id_index(made->resv);
}

static void model_applied(const reservations_outcome *outcome) {
    uint8_t slot = fuzz_change_index(outcome->change);
    if (slot >= FUZZ_CHANGES || expected.state[slot] != RESV_ENTRY_WAITING) return;
    expected.state[slot] = RESV_ENTRY_APPLIED;
    if (outcome->applies == 0 || expected.kind[slot] != RESERVATIONS_KIND_BOOK) return;
    if (expected.resv[slot] < FUZZ_IDS) expected.present[expected.resv[slot]] = true;
}

static void model_closed(uint16_t kind, uint32_t change) {
    uint8_t slot = fuzz_change_index(change);
    if (slot >= FUZZ_CHANGES) return;
    if (kind == RESERVATIONS_FAILED && expected.state[slot] == RESV_ENTRY_WAITING) expected.state[slot] = RESV_ENTRY_FAILED;
    if (kind == RESERVATIONS_CHANGE_FORGOTTEN && expected.state[slot] >= RESV_ENTRY_APPLIED) {
        expected.state[slot] = RESV_ENTRY_FREE;
    }
}

static void model_presence(uint16_t kind, const uint8_t identity[16]) {
    uint8_t slot = fuzz_id_index(identity);
    if (slot == 0 || slot >= FUZZ_IDS) return;
    expected.present[slot] = kind == RESERVATIONS_SET;
}

static void model_fold(uint16_t kind, const unsigned char *payload, uint32_t length) {
    static _Alignas(8) unsigned char copy[sizeof(reservations_requested)];
    memset(copy, 0, sizeof copy);
    memcpy(copy, payload, length < sizeof copy ? length : sizeof copy);
    if (kind == RESERVATIONS_SET) model_presence(kind, copy);
    if (kind == RESERVATIONS_REMOVED && fuzz_id_index(copy) < FUZZ_IDS) expected.present[fuzz_id_index(copy)] = false;
    if (kind == RESERVATIONS_REQUESTED) model_requested((const reservations_requested *)(const void *)copy);
    if (kind == RESERVATIONS_APPLIED) model_applied((const reservations_outcome *)(const void *)copy);
    if (kind == RESERVATIONS_FAILED || kind == RESERVATIONS_CHANGE_FORGOTTEN) {
        uint32_t change;
        memcpy(&change, copy, sizeof change);
        model_closed(kind, change);
    }
}

static uint8_t known_ids[FUZZ_IDS][16];

static bool record_present(const resv_book *book, const uint8_t identity[16]) {
    for (uint32_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const resv_record *record = &book->records[index];
        if ((record->flags & RESV_RECORD_USED) != 0 && memcmp(record->core.reservation, identity, 16) == 0) return true;
    }
    return false;
}

static uint8_t present_mask(const resv_book *book, uint32_t *used) {
    uint8_t mask = 0;
    *used = 0;
    for (uint32_t index = 0; index < RESV_RECORDS_CAP; index++) {
        const resv_record *record = &book->records[index];
        if ((record->flags & RESV_RECORD_USED) == 0) continue;
        (*used)++;
        for (uint8_t slot = 0; slot < FUZZ_IDS; slot++) {
            if (memcmp(record->core.reservation, known_ids[slot], 16) == 0) mask = (uint8_t)(mask | (1u << slot));
        }
    }
    return mask;
}

static void check_model(const resv_book *book) {
    uint32_t used;
    uint8_t mask = present_mask(book, &used);
    uint32_t count = 0;
    for (uint8_t slot = 0; slot < FUZZ_IDS; slot++) {
        require(((mask >> slot) & 1u) == (expected.present[slot] ? 1u : 0u));
        count += expected.present[slot] ? 1u : 0u;
    }
    require(book->n_records == count && used == count);
    for (uint8_t slot = 1; slot < FUZZ_CHANGES; slot++) {
        const resv_entry *entry = resv_entry_of(book, fuzz_changes[slot]);
        require((entry == NULL ? RESV_ENTRY_FREE : entry->state) == expected.state[slot]);
    }
}

static uint32_t blob_size(const resv_book *book, uint32_t offset) {
    uint32_t size = RESV_BLOB_HEADER;
    for (uint32_t field = 0; field < RESV_TEXT_FIELDS; field++) {
        const uint8_t *place = book->pool + offset + LENGTHS_AT + 2u * field;
        size += (uint32_t)place[0] | ((uint32_t)place[1] << 8);
    }
    return size;
}

static bool owner_alive(const resv_book *book, uint32_t offset) {
    uint32_t change;
    if (book->pool[offset + KIND_AT] == RESV_OWNER_RECORD) return record_present(book, book->pool + offset);
    if (book->pool[offset + KIND_AT] != RESV_OWNER_CHANGE) return false;
    memcpy(&change, book->pool + offset, sizeof change);
    return resv_entry_of(book, change) != NULL;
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
        require(owner_alive(book, offset));
        offset += size;
        blobs++;
    }
    require(blobs == book->n_blobs);
}

static void check_pool_tail(const resv_book *book) {
    static const uint8_t zeros[RESV_POOL_BYTES];
    require(memcmp(book->pool + book->used, zeros, RESV_POOL_BYTES - book->used) == 0);
}

static void read_all(const resv_book *book, const uint8_t *seed) {
    static resv_outbound out;
    static const uint16_t lengths[RESV_TEXT_FIELDS] = {1, RESERVATIONS_PHONE_MAX, 0, RESERVATIONS_NOTES_MAX, 2};
    resv_tally tally;
    uint8_t identity[16];
    resv_filter filter = {.with_cancelled = seed[3] % 2u == 0u};
    resv_fuzz_id(seed[1], identity);
    bench_event_id(filter.event, 1u + seed[2] % 3u);
    (void)resv_view(book, identity, &rows[0]);
    for (uint8_t field = 0; field <= RESV_TEXT_FIELDS + 1u; field++) require(resv_view_text(book, identity, field).len <= 1024);
    (void)resv_list_event(book, &filter, rows, LIST_CAP);
    (void)resv_history(book, identity, history, LIST_CAP);
    (void)resv_next_outbound(book, &out);
    (void)resv_outbound_of(book, fuzz_changes[seed[4] % FUZZ_CHANGES], &out);
    resv_counts(book, &tally);
    require(tally.records == book->n_records);
    require(resv_record_ids(book, NULL, ids, LIST_CAP) == (book->n_records < LIST_CAP ? book->n_records : LIST_CAP));
    (void)resv_table_taken(book, identity, filter.event, "booth-1\0\0\0\0\0\0\0\0");
    (void)resv_booking_room(book);
    (void)resv_forgettable(book);
    (void)resv_first_misfit(book, fuzz_changes[seed[5] % FUZZ_CHANGES], lengths);
}

static void check_all(const uint8_t *seed, bool read) {
    const resv_book *book = resv_bench_book();
    check_model(book);
    check_pool(book);
    if (read) read_all(book, seed);
}

static uint32_t wakes_posted(void) {
    uint32_t wakes = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; evtest_output(&resv_bench_kit()->bench, index, &head, &payload); index++) {
        if (head.kind == RESERVATIONS_CLOCK_WAKE) wakes++;
    }
    return wakes;
}

static void check_owed(void) {
    uint32_t need = resv_bench_need();
    uint32_t wake_s = resv_bench_book()->wake_s;
    if (need > 0) require(wake_s > 0 && wake_s <= need);
}

static void check_posted(uint16_t kind) {
    uint32_t expected_wakes = kind == RESERVATIONS_CLOCK_TICK ? resv_bench_need() : 0u;
    require(wakes_posted() == expected_wakes);
    check_owed();
}

static void fold_stored(const uint8_t *seed) {
    fuzz_record record = resv_fuzz_fold_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = resv_fuzz_payload, .stored = true};
    evtest_rc result;
    event.time_us = resv_fuzz_time(seed[9], resv_fuzz_u64(seed + 8));
    result = evtest_kit_fold(resv_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) model_fold(record.kind, resv_fuzz_payload, record.len);
    if (result != EVTEST_OK || record.kind != RESERVATIONS_REQUESTED) return;
    require(bench_wake_after(record.kind, resv_fuzz_payload, record.len, event.time_us) == EVTEST_OK);
    require(resv_bench_book()->wake_s == 1u);
    check_owed();
}

static void fold_outputs(void) {
    for (uint32_t index = 0; index < evtest_output_count(&resv_bench_kit()->bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        require(evtest_output(&resv_bench_kit()->bench, index, &head, &payload) && payload != NULL);
        model_fold(head.kind, payload, head.len);
    }
}

static void deliver(const uint8_t *seed) {
    fuzz_record record = resv_fuzz_step_record(seed);
    evtest_event event = {.kind = record.kind, .len = record.len, .payload = resv_fuzz_payload, .stored = seed[0] >= 128};
    evtest_rc result;
    event.time_us = resv_fuzz_time(seed[9], resv_fuzz_u64(seed + 8));
    result = evtest_kit_step(resv_bench_kit(), &event);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result != EVTEST_OK) return;
    fold_outputs();
    check_posted(record.kind);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size / FUZZ_OP_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    memset(&expected, 0, sizeof expected);
    resv_bench_judge(false);
    for (uint8_t slot = 0; slot < FUZZ_IDS; slot++) resv_fuzz_id(slot, known_ids[slot]);
    require(resv_bench_reset());
    if (count > stored + STEP_MAX) count = stored + STEP_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + index * FUZZ_OP_BYTES;
        if (index < stored) fold_stored(seed);
        else deliver(seed);
        check_all(seed, index + 1u == count || index % 8u == 7u);
    }
    check_pool_tail(resv_bench_book());
    memcpy(&before, resv_bench_book(), sizeof before);
    require(resv_bench_refold());
    require(memcmp(&before, resv_bench_book(), sizeof before) == 0);
    return 0;
}
