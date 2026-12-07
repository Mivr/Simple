#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static _Alignas(8) unsigned char wide_payload[EV_MAX_PAYLOAD_BYTES + 8];
static ev_entry wide_entry;

static void open_below_the_push_mark(ctest_t *test) {
    simfs_fault_t limit;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    limit.kind = SIMFS_FAULT_NO_SPACE;
    limit.arg = kit_file_size() + kit_host.push_mark - 1u;
    CHECK(test, simfs_fault(&kit_fs, &limit));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK(test, kit_host.free_bytes < kit_host.push_mark);
}

static void widen_the_ask_entry(void) {
    const evplan_kind *kind = evplan_kind_of(&kit_host.plan, FRONT, DESK_ASK);
    evplan_kind *row = (evplan_kind *)(uintptr_t)kind;
    wide_entry = evhost_desk_ask_entry;
    wide_entry.tail_max_bytes = EV_MAX_PAYLOAD_BYTES;
    row->entry = &wide_entry;
}

static void t_push_below_the_mark_refuses_a_started_input(ctest_t *test) {
    ev_started started = {.starts = 1};
    evhost_input input = kit_input(FRONT, EV_KIND_STARTED, &started, sizeof started);
    open_below_the_push_mark(test);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_NOT_INPUT);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
}

static void t_push_below_the_mark_refuses_a_payload_over_the_maximum(ctest_t *test) {
    uint32_t len = EV_MAX_PAYLOAD_BYTES + 1u;
    desk_ask ask = {.value = 1, .act = ACT_QUIET, .tail_bytes = (uint16_t)(len - sizeof ask), .reserved = 0};
    evhost_input input = kit_input(FRONT, DESK_ASK, wide_payload, len);
    open_below_the_push_mark(test);
    widen_the_ask_entry();
    memset(wide_payload, 'a', sizeof wide_payload);
    memcpy(wide_payload, &ask, sizeof ask);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_INVALID);
    input.len = (uint32_t)sizeof ask + ASK_TAIL_MAX;
    ask.tail_bytes = ASK_TAIL_MAX;
    memcpy(wide_payload, &ask, sizeof ask);
    CHECK_EQ_I64(test, evhost_push(&kit_host, &input), EVHOST_FULL);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 0);
}

CTEST_SUITE("evhost_push_low",
            {"push_below_the_mark_refuses_a_started_input", t_push_below_the_mark_refuses_a_started_input},
            {"push_below_the_mark_refuses_a_payload_over_the_maximum",
             t_push_below_the_mark_refuses_a_payload_over_the_maximum})
