#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_direct.h"

enum { ARRIVAL_LATE = 1335, NO_SUCH_CHANGE = 99, OPERATIONS = 7, WRONG_SERVICE = 0 };

static uint32_t waiting_update(void) {
    reservations_requested request = fx_request(RESERVATIONS_KIND_UPDATE, fx_resv_a, RESERVATIONS_CHANGE_ARRIVAL);
    request.arrival_min = ARRIVAL_LATE;
    return fx_prepared(&request, NULL);
}

static bool refused_go(const outcall_go *outgoing) { return d1_request_bench_step_go(outgoing) == EVTEST_OK && d1_request_bench_refused(); }

static bool refused_arg(uint16_t operation, const void *arg) {
    outcall_go outgoing = d1_request_bench_go_of(operation, arg);
    return refused_go(&outgoing);
}

static void t_a_change_that_is_not_ready_builds_nothing(ctest_t *test) {
    uint32_t change = waiting_update();
    d1_arg_change arg;
    CHECK(test, change != 0);
    CHECK(test, fx_change_arg(change, 0, &arg));
    arg.change = NO_SUCH_CHANGE;
    CHECK(test, refused_arg(D1_OP_PUSH, &arg));
    CHECK(test, fx_change_arg(change, 0, &arg));
    CHECK(test, fx_applied(change));
    CHECK(test, refused_arg(D1_OP_CHECK, &arg));
}

static void t_a_change_argument_that_differs_from_the_change_builds_nothing(ctest_t *test) {
    uint32_t change = waiting_update();
    d1_arg_change arg;
    bench_sent sent;
    CHECK(test, fx_change_arg(change, 0, &arg));
    CHECK(test, d1_request_bench_built(D1_OP_PUSH, &arg, &sent));
    arg.arrival_min = ARRIVAL_LATE + 1;
    CHECK(test, refused_arg(D1_OP_PUSH, &arg));
    CHECK(test, fx_change_arg(change, 0, &arg));
    arg.notes_hash ^= 1;
    CHECK(test, refused_arg(D1_OP_CHECK, &arg));
}

static void t_a_missing_reservation_slice_builds_nothing(ctest_t *test) {
    uint32_t change = waiting_update();
    d1_arg_change arg;
    CHECK(test, fx_change_arg(change, 0, &arg));
    CHECK(test, d1_request_bench_open());
    CHECK(test, refused_arg(D1_OP_CHECK, &arg));
    CHECK(test, refused_arg(D1_OP_PUSH, &arg));
}

static void t_scratch_one_byte_too_small_builds_nothing(ctest_t *test) {
    d1_arg_page page;
    outcall_go outgoing;
    direct_setup setup = {.scratch_bytes = d1_request_module.scratch_bytes};
    bench_sent sent;
    memset(&page, 0, sizeof page);
    outgoing = d1_request_bench_go_of(D1_OP_EVENTS, &page);
    d1_request_direct_open();
    CHECK(test, d1_request_direct_go(&outgoing, &setup) && d1_request_direct_sent(&sent));
    setup.scratch_bytes--;
    CHECK(test, d1_request_direct_go(&outgoing, &setup) && direct_refused());
    setup.scratch_bytes = 0;
    CHECK(test, d1_request_direct_go(&outgoing, &setup) && direct_refused());
    CHECK(test, d1_request_module.scratch_bytes <= sizeof(d1_request_scratch));
}

static void t_a_wrong_adapter_or_operation_builds_nothing(ctest_t *test) {
    d1_arg_page page;
    outcall_go outgoing;
    memset(&page, 0, sizeof page);
    CHECK(test, d1_request_bench_open());
    outgoing = d1_request_bench_go_of(D1_OP_EVENTS, &page);
    outgoing.service = WRONG_SERVICE;
    CHECK(test, refused_go(&outgoing));
    outgoing.service = D1_REQUEST_SERVICE + 1;
    CHECK(test, refused_go(&outgoing));
    CHECK(test, refused_arg(0, &page));
    CHECK(test, refused_arg(D1_OP_PUSH + 1, &page));
    CHECK(test, refused_arg(UINT16_MAX, &page));
}

static void t_a_reserved_byte_in_any_argument_builds_nothing(ctest_t *test) {
    const uint16_t ops[OPERATIONS] = {D1_OP_RESV_CHANGED, D1_OP_RESV_ALL, D1_OP_RESV_MISSING, D1_OP_EVENTS,
                                      D1_OP_SERIES,       D1_OP_CHECK,    D1_OP_PUSH};
    const size_t reserved_at[OPERATIONS] = {offsetof(d1_arg_changed, reserved) + 29, offsetof(d1_arg_page, reserved),
                                            offsetof(d1_arg_missing, reserved) + 20, offsetof(d1_arg_page, reserved) + 7,
                                            offsetof(d1_arg_page, reserved) + 20,    offsetof(d1_arg_change, reserved),
                                            offsetof(d1_arg_change, reserved) + 4};
    uint8_t arg[D1_ARG_BYTES];
    CHECK(test, d1_request_bench_open());
    for (size_t place = 0; place < OPERATIONS; place++) {
        memset(arg, 0, sizeof arg);
        arg[reserved_at[place]] = 1;
        CHECK(test, refused_arg(ops[place], arg));
    }
}

static void t_a_change_kind_outside_one_to_four_builds_nothing(ctest_t *test) {
    uint32_t change = waiting_update();
    d1_arg_change arg;
    CHECK(test, fx_change_arg(change, 0, &arg));
    arg.kind = 0;
    CHECK(test, refused_arg(D1_OP_PUSH, &arg));
    arg.kind = RESERVATIONS_KIND_BOOK + 1;
    CHECK(test, refused_arg(D1_OP_CHECK, &arg));
}

static void t_a_null_argument_builds_nothing(ctest_t *test) {
    d1_arg_page page;
    outcall_go outgoing;
    direct_setup setup = {.scratch_bytes = d1_request_module.scratch_bytes, .no_venue = true};
    memset(&page, 0, sizeof page);
    outgoing = d1_request_bench_go_of(D1_OP_EVENTS, &page);
    d1_request_direct_open();
    CHECK(test, d1_request_direct_go(&outgoing, &setup) && direct_refused());
    setup.no_venue = false;
    setup.no_room = true;
    CHECK(test, d1_request_direct_go(&outgoing, &setup));
    CHECK_EQ_U64(test, d1_request_direct_outputs(), 0);
    setup.no_room = false;
    CHECK(test, d1_request_direct_go(&outgoing, &setup));
    CHECK_EQ_U64(test, d1_request_direct_outputs(), 1);
}

static outside_venue_outbound sample_outbound(void) {
    outside_venue_outbound outbound;
    memset(&outbound, 0, sizeof outbound);
    outbound.request.change = 12;
    outbound.request.kind = RESERVATIONS_KIND_UPDATE;
    outbound.request.fields = RESERVATIONS_CHANGE_TABLE | RESERVATIONS_CHANGE_NOTES;
    outbound.request.texts = RESERVATIONS_TEXT_BIT_NOTES;
    outbound.request.party = 3;
    outbound.request.arrival_min = ARRIVAL_LATE;
    memcpy(outbound.request.table, "C7", 2);
    d1_request_fx_id(fx_resv_a, outbound.request.resv);
    outbound.text[RESERVATIONS_FIELD_NOTES - 1] = fx_str("foobar");
    return outbound;
}

static void t_change_arg_copies_the_change_and_hashes_the_notes(ctest_t *test) {
    outside_venue_outbound outbound = sample_outbound();
    d1_arg_change arg;
    d1_arg_change want;
    memset(&want, 0, sizeof want);
    want.change = 12;
    want.rounds = 4;
    want.kind = RESERVATIONS_KIND_UPDATE;
    want.fields = RESERVATIONS_CHANGE_TABLE | RESERVATIONS_CHANGE_NOTES;
    want.texts = RESERVATIONS_TEXT_BIT_NOTES;
    d1_request_fx_id(fx_resv_a, want.resv);
    memcpy(want.table, "C7", 2);
    want.notes_hash = 0x85944171f73967e8u;
    want.arrival_min = ARRIVAL_LATE;
    want.party = 3;
    memset(&arg, 0xEE, sizeof arg);
    CHECK(test, d1_request_change_arg(&outbound, 4, &arg));
    CHECK_EQ_MEM(test, &arg, sizeof arg, &want, sizeof want);
    CHECK(test, !d1_request_change_arg(NULL, 0, &arg));
    CHECK(test, !d1_request_change_arg(&outbound, 0, NULL));
}

CTEST_SUITE("d1_request_refuse", {"a_change_that_is_not_ready_builds_nothing", t_a_change_that_is_not_ready_builds_nothing},
            {"a_change_argument_that_differs_from_the_change_builds_nothing",
             t_a_change_argument_that_differs_from_the_change_builds_nothing},
            {"a_missing_reservation_slice_builds_nothing", t_a_missing_reservation_slice_builds_nothing},
            {"scratch_one_byte_too_small_builds_nothing", t_scratch_one_byte_too_small_builds_nothing},
            {"a_wrong_adapter_or_operation_builds_nothing", t_a_wrong_adapter_or_operation_builds_nothing},
            {"a_reserved_byte_in_any_argument_builds_nothing", t_a_reserved_byte_in_any_argument_builds_nothing},
            {"a_change_kind_outside_one_to_four_builds_nothing", t_a_change_kind_outside_one_to_four_builds_nothing},
            {"a_null_argument_builds_nothing", t_a_null_argument_builds_nothing},
            {"change_arg_copies_the_change_and_hashes_the_notes", t_change_arg_copies_the_change_and_hashes_the_notes})
