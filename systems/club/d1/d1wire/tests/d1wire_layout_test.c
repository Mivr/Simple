#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_LIMITED = 429 };

static void t_the_page_argument_and_answer_fill_their_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(d1_arg_page_t), 56);
    CHECK_EQ_U64(t, offsetof(d1_arg_page_t, after_issued), 16);
    CHECK_EQ_U64(t, offsetof(d1_arg_page_t, page), 32);
    CHECK_EQ_U64(t, offsetof(d1_arg_page_t, flags), 34);
    CHECK_EQ_U64(t, offsetof(d1_arg_page_t, reserved), 35);
    CHECK_EQ_U64(t, sizeof(d1_done_page_t), 48);
    CHECK_EQ_U64(t, offsetof(d1_done_page_t, flags), 1);
    CHECK_EQ_U64(t, offsetof(d1_done_page_t, rows), 2);
    CHECK_EQ_U64(t, offsetof(d1_done_page_t, skipped), 4);
    CHECK_EQ_U64(t, offsetof(d1_done_page_t, last_row), 8);
    CHECK_EQ_U64(t, offsetof(d1_done_page_t, last_issued), 24);
}

static void t_the_changed_argument_and_answer_fill_their_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(d1_arg_changed_t), 56);
    CHECK_EQ_U64(t, offsetof(d1_arg_changed_t, from_id), 8);
    CHECK_EQ_U64(t, offsetof(d1_arg_changed_t, page), 24);
    CHECK_EQ_U64(t, offsetof(d1_arg_changed_t, reserved), 26);
    CHECK_EQ_U64(t, sizeof(d1_done_changed_t), 48);
    CHECK_EQ_U64(t, offsetof(d1_done_changed_t, rows), 2);
    CHECK_EQ_U64(t, offsetof(d1_done_changed_t, skipped), 4);
    CHECK_EQ_U64(t, offsetof(d1_done_changed_t, last_ms), 8);
    CHECK_EQ_U64(t, offsetof(d1_done_changed_t, last_id), 16);
}

static void t_the_missing_and_change_arguments_and_answers_fill_their_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(d1_arg_missing_t), 56);
    CHECK_EQ_U64(t, offsetof(d1_arg_missing_t, upto), 16);
    CHECK_EQ_U64(t, offsetof(d1_arg_missing_t, count), 32);
    CHECK_EQ_U64(t, offsetof(d1_arg_missing_t, from_lowest), 34);
    CHECK_EQ_U64(t, sizeof(d1_done_missing_t), 48);
    CHECK_EQ_U64(t, offsetof(d1_done_missing_t, refused), 1);
    CHECK_EQ_U64(t, offsetof(d1_done_missing_t, rows), 2);
    CHECK_EQ_U64(t, offsetof(d1_done_missing_t, dropped), 4);
    CHECK_EQ_U64(t, sizeof(d1_arg_change_t), 56);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, rounds), 4);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, kind), 5);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, fields), 6);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, texts), 7);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, resv), 8);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, table), 24);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, notes_hash), 40);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, arrival_min), 48);
    CHECK_EQ_U64(t, offsetof(d1_arg_change_t, party), 50);
    CHECK_EQ_U64(t, sizeof(d1_done_change_t), 48);
    CHECK_EQ_U64(t, offsetof(d1_done_change_t, change), 4);
}

static void t_the_session_holds_eight_brands_in_712_bytes(ctest_t *t) {
    CHECK_EQ_U64(t, sizeof(d1_brand_t), 88);
    CHECK_EQ_U64(t, offsetof(d1_brand_t, brand), 16);
    CHECK_EQ_U64(t, sizeof(d1wire_session_t), 712);
    CHECK_EQ_U64(t, offsetof(d1wire_session_t, n_brands), 704);
    CHECK_EQ_U64(t, D1_BRANDS_MAX, 8);
}

static void t_the_operations_and_limits_have_their_contract_values(ctest_t *t) {
    CHECK_EQ_U64(t, D1_OP_RESV_CHANGED, 1);
    CHECK_EQ_U64(t, D1_OP_RESV_ALL, 2);
    CHECK_EQ_U64(t, D1_OP_RESV_MISSING, 3);
    CHECK_EQ_U64(t, D1_OP_EVENTS, 4);
    CHECK_EQ_U64(t, D1_OP_SERIES, 5);
    CHECK_EQ_U64(t, D1_OP_CHECK, 6);
    CHECK_EQ_U64(t, D1_OP_PUSH, 7);
    CHECK_EQ_U64(t, D1_EVENTS_PAGE, 50);
    CHECK_EQ_U64(t, D1_SERIES_PAGE, 200);
    CHECK_EQ_U64(t, D1_RESV_PAGE, 25);
    CHECK_EQ_U64(t, D1_MISSING_PAGE, 128);
    CHECK_EQ_U64(t, D1_MISSING_DROP_MAX, 32);
    CHECK_EQ_U64(t, D1_PARSE_ARENA_BYTES, 16384);
    CHECK_EQ_U64(t, D1_DONE_UNSURE, 6);
}

static void t_build_and_parse_fill_the_adapter_row(ctest_t *t) {
    const club_adapter_t row = {"website", CLUB_ADAPTER_D1, CLUB_SLICE_D1, sizeof(d1wire_session_t),
                                d1wire_build, d1wire_parse, NULL};
    club_config_t config;
    club_slices_t slices;
    club_commands_t commands;
    club_net_wanted_t wanted;
    club_request_t request;
    core_buf_t scratch;
    core_arena_t arena = {NULL, 0, 0};
    static char room[D1FX_SCRATCH_ROOM];
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    d1_arg_page_t page;
    d1fx_reset();
    config = d1fx_config();
    slices = d1fx_slices();
    commands = d1fx_commands();
    memset(&page, 0, sizeof page);
    wanted = d1fx_wanted(D1_OP_SERIES, &page, sizeof page);
    CHECK_EQ_U64(t, row.session_bytes, 712);
    CHECK(t, core_buf_init(&scratch, room, sizeof room));
    CHECK(t, row.build(d1fx_session(), &config, &slices, &wanted, &scratch, &request));
    CHECK_EQ_I64(t, row.parse(d1fx_session(), &wanted, HTTP_LIMITED, d1fx_str(""), &arena, &commands, done),
                 CLUB_NET_LIMITED);
}

CTEST_SUITE("d1wire_layout",
            {"the_page_argument_and_answer_fill_their_bytes", t_the_page_argument_and_answer_fill_their_bytes},
            {"the_changed_argument_and_answer_fill_their_bytes", t_the_changed_argument_and_answer_fill_their_bytes},
            {"the_missing_and_change_arguments_and_answers_fill_their_bytes",
             t_the_missing_and_change_arguments_and_answers_fill_their_bytes},
            {"the_session_holds_eight_brands_in_712_bytes", t_the_session_holds_eight_brands_in_712_bytes},
            {"the_operations_and_limits_have_their_contract_values",
             t_the_operations_and_limits_have_their_contract_values},
            {"build_and_parse_fill_the_adapter_row", t_build_and_parse_fill_the_adapter_row})
