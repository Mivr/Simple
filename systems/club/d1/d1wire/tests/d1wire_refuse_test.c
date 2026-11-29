#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { ARRIVAL_LATE = 1335, NO_SUCH_CHANGE = 99 };

static const int64_t at_utc = 1796497200;

static club_net_wanted_t change_wanted(uint16_t operation, uint32_t change) {
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    memset(&arg, 0, sizeof arg);
    if (resv_outbound(d1fx_resv(), d1fx_texts(), change, &outbound)) (void)d1wire_change_arg(&outbound, 0, &arg);
    return d1fx_wanted(operation, &arg, sizeof arg);
}

static uint32_t waiting_update(void) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    d1fx_id(d1fx_resv_a, request.resv);
    request.at_utc = at_utc;
    request.person = D1FX_PERSON;
    request.kind = RESV_UPDATE;
    request.fields = RESV_F_ARRIVAL;
    request.arrival_min = ARRIVAL_LATE;
    d1fx_reset();
    if (!d1fx_prepare() || !d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE)) return 0;
    return d1fx_request(&request, NULL);
}

static bool refused(const club_net_wanted_t *wanted) {
    club_request_t request, untouched;
    memset(&request, 0x5A, sizeof request);
    untouched = request;
    return !d1fx_build(wanted, &request) && memcmp(&request, &untouched, sizeof request) == 0;
}

static void t_a_change_that_is_not_ready_builds_nothing(ctest_t *t) {
    uint32_t change = waiting_update();
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change);
    resv_outcome_t applied;
    d1_arg_change_t arg;
    CHECK(t, change != 0);
    memcpy(&arg, wanted.arg, sizeof arg);
    arg.change = NO_SUCH_CHANGE;
    memcpy(wanted.arg, &arg, sizeof arg);
    CHECK(t, refused(&wanted));
    wanted = change_wanted(D1_OP_CHECK, change);
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    CHECK(t, d1fx_run(RESV_APPLY, &applied, sizeof applied));
    CHECK(t, refused(&wanted));
}

static void t_a_change_argument_that_differs_from_the_change_builds_nothing(ctest_t *t) {
    uint32_t change = waiting_update();
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change);
    d1_arg_change_t arg;
    club_request_t request;
    CHECK(t, d1fx_build(&wanted, &request));
    memcpy(&arg, wanted.arg, sizeof arg);
    arg.arrival_min = ARRIVAL_LATE + 1;
    memcpy(wanted.arg, &arg, sizeof arg);
    CHECK(t, refused(&wanted));
}

static void t_a_missing_reservation_slice_builds_nothing(ctest_t *t) {
    uint32_t change = waiting_update();
    club_net_wanted_t wanted = change_wanted(D1_OP_CHECK, change);
    d1fx_hide_slice(RESV_SLICE_TEXTS);
    CHECK(t, refused(&wanted));
    d1fx_hide_slice(RESV_SLICE_CORE);
    CHECK(t, refused(&wanted));
}

static void t_scratch_one_byte_too_small_builds_nothing(ctest_t *t) {
    uint32_t change = waiting_update();
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change);
    club_request_t request;
    size_t need;
    CHECK(t, d1fx_build(&wanted, &request));
    need = request.path.len + request.authorization.len + request.body.len;
    CHECK(t, d1fx_build_in(&wanted, need + 1, &request));
    CHECK_EQ_U64(t, request.path.len + request.authorization.len + request.body.len, need);
    CHECK(t, !d1fx_build_in(&wanted, need, &request));
    CHECK(t, !d1fx_build_in(&wanted, 64, &request));
}

static void t_a_wrong_adapter_or_operation_builds_nothing(ctest_t *t) {
    d1_arg_page_t page;
    club_net_wanted_t wanted;
    memset(&page, 0, sizeof page);
    d1fx_reset();
    wanted = d1fx_wanted(D1_OP_EVENTS, &page, sizeof page);
    wanted.adapter = CLUB_ADAPTER_ICASH;
    CHECK(t, refused(&wanted));
    wanted = d1fx_wanted(0, &page, sizeof page);
    CHECK(t, refused(&wanted));
    wanted = d1fx_wanted(D1_OP_PUSH + 1, &page, sizeof page);
    CHECK(t, refused(&wanted));
}

static void t_a_reserved_byte_in_any_argument_builds_nothing(ctest_t *t) {
    const uint16_t ops[7] = {D1_OP_RESV_CHANGED, D1_OP_RESV_ALL, D1_OP_RESV_MISSING, D1_OP_EVENTS,
                             D1_OP_SERIES,       D1_OP_CHECK,    D1_OP_PUSH};
    const size_t reserved_at[7] = {offsetof(d1_arg_changed_t, reserved) + 29, offsetof(d1_arg_page_t, reserved),
                                   offsetof(d1_arg_missing_t, reserved) + 20, offsetof(d1_arg_page_t, reserved) + 7,
                                   offsetof(d1_arg_page_t, reserved) + 20,    offsetof(d1_arg_change_t, reserved),
                                   offsetof(d1_arg_change_t, reserved) + 4};
    uint8_t arg[CLUB_NET_ARG_BYTES];
    d1fx_reset();
    for (size_t pos = 0; pos < 7; pos++) {
        club_net_wanted_t wanted;
        memset(arg, 0, sizeof arg);
        arg[reserved_at[pos]] = 1;
        wanted = d1fx_wanted(ops[pos], arg, sizeof arg);
        CHECK(t, refused(&wanted));
    }
}

static void t_a_null_argument_builds_nothing(ctest_t *t) {
    d1_arg_page_t page;
    club_net_wanted_t wanted;
    club_config_t config = d1fx_config(), no_get = {NULL, NULL};
    club_slices_t slices = d1fx_slices();
    club_request_t request;
    core_buf_t scratch;
    static char room[D1FX_SCRATCH_ROOM];
    memset(&page, 0, sizeof page);
    d1fx_reset();
    wanted = d1fx_wanted(D1_OP_EVENTS, &page, sizeof page);
    CHECK(t, core_buf_init(&scratch, room, sizeof room));
    CHECK(t, !d1wire_build(NULL, &config, &slices, &wanted, &scratch, &request));
    CHECK(t, !d1wire_build(d1fx_session(), NULL, &slices, &wanted, &scratch, &request));
    CHECK(t, !d1wire_build(d1fx_session(), &no_get, &slices, &wanted, &scratch, &request));
    CHECK(t, !d1wire_build(d1fx_session(), &config, NULL, &wanted, &scratch, &request));
    CHECK(t, !d1wire_build(d1fx_session(), &config, &slices, NULL, &scratch, &request));
    CHECK(t, !d1wire_build(d1fx_session(), &config, &slices, &wanted, NULL, &request));
    CHECK(t, !d1wire_build(d1fx_session(), &config, &slices, &wanted, &scratch, NULL));
    CHECK(t, d1wire_build(d1fx_session(), &config, &slices, &wanted, &scratch, &request));
}

static void t_change_arg_copies_the_change_and_hashes_the_notes(ctest_t *t) {
    resv_outbound_t outbound;
    d1_arg_change_t arg, want;
    memset(&outbound, 0, sizeof outbound);
    outbound.request.change = 12;
    outbound.request.kind = RESV_UPDATE;
    outbound.request.fields = RESV_F_TABLE | RESV_F_NOTES;
    outbound.request.texts = RESV_T_NOTES;
    outbound.request.party = 3;
    outbound.request.arrival_min = ARRIVAL_LATE;
    memcpy(outbound.request.table, "C7", 2);
    d1fx_id(d1fx_resv_a, outbound.request.resv);
    outbound.text[RESV_TEXT_NOTES - 1] = d1fx_str("foobar");
    memset(&want, 0, sizeof want);
    want.change = 12;
    want.rounds = 4;
    want.kind = RESV_UPDATE;
    want.fields = RESV_F_TABLE | RESV_F_NOTES;
    want.texts = RESV_T_NOTES;
    d1fx_id(d1fx_resv_a, want.resv);
    memcpy(want.table, "C7", 2);
    want.notes_hash = 0x85944171f73967e8u;
    want.arrival_min = ARRIVAL_LATE;
    want.party = 3;
    memset(&arg, 0xEE, sizeof arg);
    CHECK(t, d1wire_change_arg(&outbound, 4, &arg));
    CHECK_EQ_MEM(t, &arg, sizeof arg, &want, sizeof want);
    CHECK(t, !d1wire_change_arg(NULL, 0, &arg));
    CHECK(t, !d1wire_change_arg(&outbound, 0, NULL));
}

CTEST_SUITE("d1wire_refuse", {"a_change_that_is_not_ready_builds_nothing", t_a_change_that_is_not_ready_builds_nothing},
            {"a_change_argument_that_differs_from_the_change_builds_nothing",
             t_a_change_argument_that_differs_from_the_change_builds_nothing},
            {"a_missing_reservation_slice_builds_nothing", t_a_missing_reservation_slice_builds_nothing},
            {"scratch_one_byte_too_small_builds_nothing", t_scratch_one_byte_too_small_builds_nothing},
            {"a_wrong_adapter_or_operation_builds_nothing", t_a_wrong_adapter_or_operation_builds_nothing},
            {"a_reserved_byte_in_any_argument_builds_nothing", t_a_reserved_byte_in_any_argument_builds_nothing},
            {"a_null_argument_builds_nothing", t_a_null_argument_builds_nothing},
            {"change_arg_copies_the_change_and_hashes_the_notes", t_change_arg_copies_the_change_and_hashes_the_notes})
