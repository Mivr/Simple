#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"

enum { SAMPLE_SYSTEM = 2, SAMPLE_BASE = 3 * EV_SCOPE_KINDS, TAIL_BYTES = 11 };

typedef struct counter_state {
    uint32_t total;
    uint16_t last_kind;
    uint16_t pad;
} counter_state;

typedef struct ledger_state {
    int64_t amounts[4];
} ledger_state;

typedef struct fixture {
    counter_state counter;
    ledger_state ledger;
    ev_view_read reads[2];
    uint16_t slots[3];
    _Alignas(8) unsigned char tail[16];
} fixture;

static ev_view fake_view(fixture *fix) {
    ev_view view;
    memset(fix, 0, sizeof *fix);
    fix->reads[0].state = &fix->counter;
    fix->reads[0].bytes = sizeof fix->counter;
    fix->reads[1].state = &fix->ledger;
    fix->reads[1].bytes = sizeof fix->ledger;
    fix->slots[0] = 1 * EV_SCOPE_KINDS + 4;
    fix->slots[1] = 2 * EV_SCOPE_KINDS + 0;
    fix->slots[2] = 15 * EV_SCOPE_KINDS + 31;
    memset(fix->tail, 0x6B, sizeof fix->tail);
    memset(&view, 0, sizeof view);
    view.reads = fix->reads;
    view.read_count = 2;
    view.slots = fix->slots;
    view.slot_count = 3;
    view.tail = fix->tail;
    view.tail_bytes = TAIL_BYTES;
    view.system = SAMPLE_SYSTEM;
    view.base = SAMPLE_BASE;
    return view;
}

static void t_view_state_returns_each_declared_read_of_its_size(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    CHECK(test, ev_view_state(&view, 0, sizeof(counter_state)) == &fix.counter);
    CHECK(test, ev_view_state(&view, 1, sizeof(ledger_state)) == &fix.ledger);
}

static void t_view_state_refuses_an_index_past_the_declared_reads(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    CHECK(test, ev_view_state(&view, 2, sizeof(counter_state)) == NULL);
    CHECK(test, ev_view_state(&view, 3, sizeof(ledger_state)) == NULL);
    CHECK(test, ev_view_state(&view, UINT32_MAX, sizeof(counter_state)) == NULL);
    view.read_count = 1;
    CHECK(test, ev_view_state(&view, 1, sizeof(ledger_state)) == NULL);
    CHECK(test, ev_view_state(&view, 0, sizeof(counter_state)) == &fix.counter);
}

static void t_view_state_refuses_a_wrong_size(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    CHECK(test, ev_view_state(&view, 0, sizeof(ledger_state)) == NULL);
    CHECK(test, ev_view_state(&view, 1, sizeof(counter_state)) == NULL);
    CHECK(test, ev_view_state(&view, 0, sizeof(counter_state) - 1) == NULL);
    CHECK(test, ev_view_state(&view, 0, sizeof(counter_state) + 1) == NULL);
    CHECK(test, ev_view_state(&view, 0, 0) == NULL);
    CHECK(test, ev_view_state(&view, 1, UINT32_MAX) == NULL);
}

static void t_view_state_with_no_reads_returns_null_without_reading_the_table(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    view.reads = NULL;
    view.read_count = 0;
    CHECK(test, ev_view_state(&view, 0, sizeof(counter_state)) == NULL);
    CHECK(test, ev_view_state(&view, 0, 0) == NULL);
}

static void t_view_tail_returns_the_tail_and_its_length(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    uint32_t bytes = 0;
    const unsigned char *tail = ev_view_tail(&view, &bytes);
    CHECK(test, tail == fix.tail);
    CHECK_EQ_U64(test, bytes, TAIL_BYTES);
}

static void t_view_tail_returns_null_and_zero_when_the_event_has_none(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    uint32_t bytes = 99;
    view.tail = NULL;
    view.tail_bytes = 0;
    CHECK(test, ev_view_tail(&view, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
}

static void t_view_kind_returns_the_relocated_kind_of_each_slot(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    CHECK_EQ_U64(test, ev_view_kind(&view, 0), 1 * EV_SCOPE_KINDS + 4);
    CHECK_EQ_U64(test, ev_view_kind(&view, 1), 2 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, ev_view_kind(&view, 2), 15 * EV_SCOPE_KINDS + 31);
}

static void t_view_kind_past_the_slots_is_no_kind(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    CHECK_EQ_U64(test, ev_view_kind(&view, 3), EV_NO_KIND);
    CHECK_EQ_U64(test, ev_view_kind(&view, 4), EV_NO_KIND);
    CHECK_EQ_U64(test, ev_view_kind(&view, UINT16_MAX), EV_NO_KIND);
    view.slot_count = 1;
    CHECK_EQ_U64(test, ev_view_kind(&view, 1), EV_NO_KIND);
    CHECK_EQ_U64(test, ev_view_kind(&view, 0), 1 * EV_SCOPE_KINDS + 4);
}

static void t_view_kind_with_no_slots_is_no_kind_without_reading_the_table(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    view.slots = NULL;
    view.slot_count = 0;
    CHECK_EQ_U64(test, ev_view_kind(&view, 0), EV_NO_KIND);
}

static void t_view_base_and_system_return_the_instance_values(ctest_t *test) {
    fixture fix;
    ev_view view = fake_view(&fix);
    CHECK_EQ_U64(test, ev_view_base(&view), SAMPLE_BASE);
    CHECK_EQ_U64(test, ev_view_system(&view), SAMPLE_SYSTEM);
    view.base = 0;
    view.system = UINT16_MAX;
    CHECK_EQ_U64(test, ev_view_base(&view), 0);
    CHECK_EQ_U64(test, ev_view_system(&view), UINT16_MAX);
}

CTEST_SUITE("evcontract_view",
    {"view_state_returns_each_declared_read_of_its_size", t_view_state_returns_each_declared_read_of_its_size},
    {"view_state_refuses_an_index_past_the_declared_reads", t_view_state_refuses_an_index_past_the_declared_reads},
    {"view_state_refuses_a_wrong_size", t_view_state_refuses_a_wrong_size},
    {"view_state_with_no_reads_returns_null_without_reading_the_table",
     t_view_state_with_no_reads_returns_null_without_reading_the_table},
    {"view_tail_returns_the_tail_and_its_length", t_view_tail_returns_the_tail_and_its_length},
    {"view_tail_returns_null_and_zero_when_the_event_has_none", t_view_tail_returns_null_and_zero_when_the_event_has_none},
    {"view_kind_returns_the_relocated_kind_of_each_slot", t_view_kind_returns_the_relocated_kind_of_each_slot},
    {"view_kind_past_the_slots_is_no_kind", t_view_kind_past_the_slots_is_no_kind},
    {"view_kind_with_no_slots_is_no_kind_without_reading_the_table",
     t_view_kind_with_no_slots_is_no_kind_without_reading_the_table},
    {"view_base_and_system_return_the_instance_values", t_view_base_and_system_return_the_instance_values})
