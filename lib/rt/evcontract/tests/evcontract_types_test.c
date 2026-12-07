#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    TALLY_ADDED = 1 * EV_SCOPE_KINDS + 5,
    TALLY_NOTED = 1 * EV_SCOPE_KINDS + 6,
    TAIL_BYTES = 5,
    RECORD_BYTES = EV_HEAD_BYTES + 16 + 8,
    OUT_BYTES = 64
};

typedef struct tally_added {
    uint32_t amount;
    uint32_t tail_bytes;
    uint64_t note;
} tally_added;

typedef struct tally_state {
    uint64_t sum;
    uint32_t tail_total;
    uint32_t events;
} tally_state;

typedef struct out_area {
    _Alignas(8) unsigned char area[OUT_BYTES];
    uint32_t reserved_len;
    uint16_t reserved_kind;
    unsigned commits;
} out_area;

static unsigned char *area_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    out_area *area = out->host;
    if (len > OUT_BYTES) return NULL;
    area->reserved_kind = kind;
    area->reserved_len = len;
    memset(area->area, 0, len);
    return area->area;
}

static void area_commit(ev_out *out) {
    out_area *area = out->host;
    area->commits++;
}

static void *no_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

static void tally_on_added(const ev_view *view, const ev_head *head, const tally_added *event, ev_out *out) {
    const tally_state *state = ev_view_state(view, 0, sizeof(tally_state));
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    tally_added noted = *event;
    unsigned char *reserved;
    if (state == NULL || tail == NULL) return;
    noted.amount = (uint32_t)(event->amount + state->sum);
    noted.tail_bytes = tail_bytes;
    noted.note = head->seq;
    reserved = ev_reserve(out, ev_view_kind(view, 0), sizeof noted);
    if (reserved == NULL) return;
    memcpy(reserved, &noted, sizeof noted);
    ev_commit(out);
}

static void tally_thunk_added(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    tally_added event;
    memcpy(&event, payload, sizeof event);
    tally_on_added(view, head, &event, out);
}

static void tally_fold_added(tally_state *state, const tally_added *event, ev_bytes tail) {
    state->sum += event->amount;
    state->tail_total += tail.len;
    state->events++;
}

static void tally_thunk_fold_added(void *state, const ev_head *head, const unsigned char *payload) {
    tally_added event;
    ev_bytes tail;
    memcpy(&event, payload, sizeof event);
    tail.bytes = payload + sizeof event;
    tail.len = (uint32_t)(head->len - sizeof event);
    tail.reserved = 0;
    tally_fold_added(state, &event, tail);
}

static void put_record(unsigned char *record, uint64_t seq, uint32_t amount) {
    ev_head head;
    tally_added event;
    memset(record, 0, RECORD_BYTES);
    memset(&head, 0, sizeof head);
    head.len = (uint32_t)(sizeof event + TAIL_BYTES);
    head.kind = TALLY_ADDED;
    head.seq = seq;
    head.time_us = INT64_MIN;
    memset(&event, 0, sizeof event);
    event.amount = amount;
    event.tail_bytes = TAIL_BYTES;
    memcpy(record, &head, sizeof head);
    memcpy(record + EV_HEAD_BYTES, &event, sizeof event);
    memset(record + EV_HEAD_BYTES + sizeof event, 0x74, TAIL_BYTES);
}

static ev_head head_of(const unsigned char *record) {
    ev_head head;
    memcpy(&head, record, sizeof head);
    return head;
}

static void t_a_fold_thunk_of_the_fold_type_folds_fixed_part_and_tail(ctest_t *test) {
    _Alignas(8) unsigned char record[RECORD_BYTES];
    tally_state state;
    ev_fold_fn fold = tally_thunk_fold_added;
    ev_head head;
    memset(&state, 0, sizeof state);
    put_record(record, 1, 30);
    head = head_of(record);
    fold(&state, &head, record + EV_HEAD_BYTES);
    put_record(record, 2, 12);
    head = head_of(record);
    fold(&state, &head, record + EV_HEAD_BYTES);
    CHECK_EQ_U64(test, state.sum, 42);
    CHECK_EQ_U64(test, state.tail_total, 2 * TAIL_BYTES);
    CHECK_EQ_U64(test, state.events, 2);
    CHECK(test, !ev_time_known(&head));
}

static ev_out area_out(out_area *area) {
    ev_out out;
    memset(area, 0, sizeof *area);
    memset(&out, 0, sizeof out);
    out.reserve = area_reserve;
    out.commit = area_commit;
    out.scratch = no_scratch;
    out.host = area;
    return out;
}

static ev_view tally_view(const ev_view_read *read, const uint16_t *slot, const unsigned char *record) {
    ev_view view;
    memset(&view, 0, sizeof view);
    view.reads = read;
    view.read_count = 1;
    view.slots = slot;
    view.slot_count = 1;
    view.tail = record + EV_HEAD_BYTES + sizeof(tally_added);
    view.tail_bytes = TAIL_BYTES;
    return view;
}

static void t_a_handler_thunk_of_the_handler_type_reads_its_view_and_emits(ctest_t *test) {
    _Alignas(8) unsigned char record[RECORD_BYTES];
    tally_state state = {100, 0, 0};
    ev_view_read read = {&state, sizeof state, 0};
    uint16_t slot = TALLY_NOTED;
    out_area area;
    ev_out out = area_out(&area);
    ev_view view = tally_view(&read, &slot, record);
    ev_handle_fn handle = tally_thunk_added;
    ev_head head;
    tally_added emitted;
    put_record(record, 7, 23);
    head = head_of(record);
    handle(&view, &head, record + EV_HEAD_BYTES, &out);
    memcpy(&emitted, area.area, sizeof emitted);
    CHECK_EQ_U64(test, area.reserved_kind, TALLY_NOTED);
    CHECK_EQ_U64(test, area.reserved_len, sizeof(tally_added));
    CHECK_EQ_U64(test, area.commits, 1);
    CHECK_EQ_U64(test, emitted.amount, 123);
    CHECK_EQ_U64(test, emitted.tail_bytes, TAIL_BYTES);
    CHECK_EQ_U64(test, emitted.note, 7);
}

static void t_a_handler_that_cannot_read_its_state_emits_nothing(ctest_t *test) {
    _Alignas(8) unsigned char record[RECORD_BYTES];
    tally_state state = {100, 0, 0};
    ev_view_read read = {&state, sizeof state - 1, 0};
    uint16_t slot = TALLY_NOTED;
    out_area area;
    ev_out out = area_out(&area);
    ev_view view = tally_view(&read, &slot, record);
    ev_head head;
    put_record(record, 8, 5);
    head = head_of(record);
    tally_thunk_added(&view, &head, record + EV_HEAD_BYTES, &out);
    CHECK_EQ_U64(test, area.commits, 0);
    CHECK_EQ_U64(test, area.reserved_len, 0);
}

static void t_scratch_of_a_module_without_scratch_is_null_and_zero(ctest_t *test) {
    out_area area;
    ev_out out = area_out(&area);
    uint32_t bytes = 77;
    CHECK(test, ev_scratch(&out, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
}

CTEST_SUITE("evcontract_types",
    {"a_fold_thunk_of_the_fold_type_folds_fixed_part_and_tail", t_a_fold_thunk_of_the_fold_type_folds_fixed_part_and_tail},
    {"a_handler_thunk_of_the_handler_type_reads_its_view_and_emits",
     t_a_handler_thunk_of_the_handler_type_reads_its_view_and_emits},
    {"a_handler_that_cannot_read_its_state_emits_nothing", t_a_handler_that_cannot_read_its_state_emits_nothing},
    {"scratch_of_a_module_without_scratch_is_null_and_zero", t_scratch_of_a_module_without_scratch_is_null_and_zero})
