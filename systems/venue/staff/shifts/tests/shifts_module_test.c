#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

static shifts_roster before;

static bool last_is_answered(void) {
    return shifts_bench_count() > 0 && shifts_bench_kind(shifts_bench_count() - 1u) == STAFF_ANSWERED_SHIFTS;
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 2, -60, 60}};
    CHECK(test, shifts_bench_scene());
    CHECK_EQ_I64(test, bench_put_position(0, "usher", 5500, true), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 1, true), EVTEST_OK);
    CHECK(test, bench_row(1, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX));
    CHECK(test, bench_note(1, BENCH_BARMAN, 1, "keys"));
    CHECK_EQ_I64(test, shifts_bench_tick(shifts_bench_start(1) + 60), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_position(99, "usher", 5500, true), EVTEST_OK);
    memcpy(&before, bench_roster(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(shifts_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_roster(), sizeof before, &before, sizeof before);
    CHECK(test, shifts_bench_entry(1) != NULL);
    CHECK(test, shifts_bench_entry(1)->state == SHIFTS_ENTRY_FROZEN);
    CHECK_EQ_U64(test, bench_roster()->n_rejected, 1);
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_BARMAN, 2, -60, 60}};
    shifts_line bad[1] = {{9, 1, 0, 0}};
    CHECK(test, shifts_bench_scene());
    CHECK_EQ_I64(test, bench_put_position(0, "usher", 5500, true), EVTEST_OK);
    CHECK(test, last_is_answered());
    CHECK_EQ_I64(test, bench_put_position(0, "usher", 5500, true), EVTEST_OK);
    CHECK(test, last_is_answered());
    CHECK_EQ_I64(test, bench_put_position(5, "usher", 5500, true), EVTEST_OK);
    CHECK(test, last_is_answered());
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 1, true), EVTEST_OK);
    CHECK(test, last_is_answered());
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 1, true), EVTEST_OK);
    CHECK(test, last_is_answered());
    CHECK_EQ_I64(test, bench_put_defaults(3, bad, 1, true), EVTEST_OK);
    CHECK(test, last_is_answered());
}

static void t_the_module_names_its_selector_its_reads_and_its_requests(ctest_t *test) {
    CHECK_EQ_U64(test, shifts_module.selector_count, 1);
    CHECK_EQ_U64(test, shifts_module.read_count, 2);
    CHECK_EQ_U64(test, shifts_module.handler_count, 7);
    CHECK_EQ_U64(test, shifts_module.selectors[0].bytes, SHIFTS_ROSTER_BYTES);
    CHECK_EQ_U64(test, shifts_module.state_bytes, SHIFTS_ROSTER_BYTES);
    CHECK_EQ_U64(test, shifts_module.handlers[0].kind, STAFF_SHIFTS_PUT_POSITION);
    CHECK_EQ_U64(test, shifts_module.handlers[1].kind, STAFF_SHIFTS_PUT_DEFAULTS);
    CHECK_EQ_U64(test, shifts_module.handlers[2].kind, STAFF_CLOCK_TICK);
    CHECK_EQ_U64(test, shifts_module.handlers[2].emits[0].most, SHIFTS_FREEZE_PER_TICK);
    CHECK_EQ_U64(test, shifts_module.handlers[3].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, shifts_module.handlers[4].kind, STAFF_ANSWERED_SHIFTS);
    CHECK_EQ_U64(test, shifts_module.handlers[5].kind, SHIFTS_SLOT_EVENT_SET);
    CHECK_EQ_U64(test, shifts_module.handlers[6].kind, SHIFTS_SLOT_EVENT_SERIES_SET);
    CHECK_EQ_U64(test, shifts_module.slot_count, 2);
    for (uint32_t index = 3; index < 7; index++) {
        CHECK_EQ_U64(test, shifts_module.handlers[index].emit_count, 1);
        CHECK_EQ_U64(test, shifts_module.handlers[index].emits[0].kind, STAFF_CLOCK_WAKE);
    }
}

static void t_a_request_copies_its_call_whole_into_the_answer(ctest_t *test) {
    staff_put_position request = {.call = shifts_bench_call(STAFF_TOOL_SET_POSITION), .pay_cents = 1};
    ev_head head;
    const unsigned char *payload = NULL;
    call_request call;
    CHECK(test, shifts_bench_open());
    request.call.ticket.conn = 0xA1B2C3D4E5F60718u;
    request.call.ticket.person = 4242;
    request.call.starts = 77;
    memcpy(request.name, "usher", 5);
    CHECK_EQ_I64(test, shifts_bench_send(STAFF_SHIFTS_PUT_POSITION, &(bench_payload){&request, sizeof request, NULL, 0}), EVTEST_OK);
    CHECK(test, evtest_output(&shifts_bench_kit()->bench, 1, &head, &payload));
    memcpy(&call, payload, sizeof call);
    CHECK_EQ_MEM(test, &call, sizeof call, &request.call, sizeof call);
}

CTEST_SUITE("shifts_module",
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"every_request_ends_with_answered", t_every_request_ends_with_answered},
    {"the_module_names_its_selector_its_reads_and_its_requests",
     t_the_module_names_its_selector_its_reads_and_its_requests},
    {"a_request_copies_its_call_whole_into_the_answer", t_a_request_copies_its_call_whole_into_the_answer})
