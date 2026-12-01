#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

static void t_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(recon_member_t), 72);
    CHECK_EQ_U64(test, offsetof(recon_member_t, ref), 8);
    CHECK_EQ_U64(test, offsetof(recon_member_t, night), 16);
    CHECK_EQ_U64(test, offsetof(recon_member_t, amount_cents), 24);
    CHECK_EQ_U64(test, offsetof(recon_member_t, decided_utc), 32);
    CHECK_EQ_U64(test, offsetof(recon_member_t, reserved), 40);
    CHECK_EQ_U64(test, sizeof(recon_dissolve_t), 24);
    CHECK_EQ_U64(test, offsetof(recon_dissolve_t, reason_len), 16);
    CHECK_EQ_U64(test, sizeof(recon_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(recon_rejected_t, command), 8);
    CHECK_EQ_U64(test, offsetof(recon_rejected_t, kind), 11);
}

static void t_the_slice_and_the_reports_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(recon_match_t), 32);
    CHECK_EQ_U64(test, sizeof(recon_member_rec_t), 40);
    CHECK_EQ_U64(test, sizeof(recon_month_t), 8);
    CHECK_EQ_U64(test, offsetof(recon_slice_t, members), 524288);
    CHECK_EQ_U64(test, offsetof(recon_slice_t, refs), 2459520);
    CHECK_EQ_U64(test, offsetof(recon_slice_t, pool), 2721664);
    CHECK_EQ_U64(test, sizeof(recon_slice_t), 3245984);
    CHECK_EQ_U64(test, sizeof(recon_transit_t), 16);
    CHECK_EQ_U64(test, sizeof(recon_open_t), 32);
    CHECK_EQ_U64(test, RECON_SLICE, 57);
}

static void t_type_ids_follow_the_contract_table(ctest_t *test) {
    CHECK_EQ_U64(test, RECON_ADD_MEMBER, 0x1010);
    CHECK_EQ_U64(test, RECON_DISSOLVE, 0x1011);
    CHECK_EQ_U64(test, RECON_PUT_TEXT, 0x1012);
    CHECK_EQ_U64(test, RECON_MEMBER_ADDED, 0x1050);
    CHECK_EQ_U64(test, RECON_DISSOLVED, 0x1051);
    CHECK_EQ_U64(test, RECON_TEXT_SET, 0x1052);
    CHECK_EQ_U64(test, RECON_REJECTED, 0x1053);
}

static void t_the_type_table_passes_the_event_check(ctest_t *test) {
    size_t row;
    CHECK(test, ev_table_check(recon_types, recon_n_types));
    CHECK_EQ_U64(test, recon_n_types, 7);
    for (row = 0; row < recon_n_types; row++) {
        bool command = recon_types[row].id < RECON_MEMBER_ADDED;
        CHECK_EQ_U64(test, recon_types[row].ver, RECON_TYPE_VERSION);
        CHECK_EQ_U64(test, recon_types[row].cls, command ? EV_EPHEMERAL : EV_DURABLE);
    }
}

static void t_the_module_wires_one_fold_and_one_reactor(ctest_t *test) {
    const club_reactor_t *reactor = &recon_module.reactors[0];
    CHECK_EQ_U64(test, recon_module.n_folds, 1);
    CHECK_EQ_U64(test, recon_module.folds[0].slice, RECON_SLICE);
    CHECK_EQ_U64(test, recon_module.folds[0].bytes, sizeof(recon_slice_t));
    CHECK_EQ_U64(test, recon_module.folds[0].n_in, 4);
    CHECK_EQ_U64(test, recon_module.n_reactors, 1);
    CHECK_EQ_U64(test, reactor->n_in, 3);
    CHECK_EQ_U64(test, reactor->n_reads, 6);
    CHECK_EQ_U64(test, reactor->reads[0], RECON_SLICE);
    CHECK_EQ_U64(test, reactor->reads[1], BANKBOOK_SLICE);
    CHECK_EQ_U64(test, reactor->reads[2], LEDGER_SLICE);
    CHECK_EQ_U64(test, reactor->reads[3], INVOICES_SLICE);
    CHECK_EQ_U64(test, reactor->reads[4], PAYREQ_SLICE);
    CHECK_EQ_U64(test, reactor->reads[5], MONTHEND_SLICE);
    CHECK_EQ_U64(test, reactor->n_emits, 4);
    CHECK_EQ_U64(test, reactor->max_emit, RECON_MAX_EMIT);
    CHECK_EQ_U64(test, reactor->rank, CLUB_RANK_DOMAIN);
}

static void check_word(ctest_t *test, core_str_t word, const char *expected) {
    CHECK_EQ_U64(test, word.len, strlen(expected));
    CHECK(test, word.ptr != NULL && memcmp(word.ptr, expected, word.len) == 0);
}

static void t_the_tool_words_name_kinds_reasons_and_classes(ctest_t *test) {
    uint8_t value = 0;
    check_word(test, recon_kind_name(RECON_LINE), "line");
    check_word(test, recon_kind_name(RECON_REASON), "reason");
    check_word(test, recon_reason_name(RECON_REASON_CARD_INCOME), "card_income");
    check_word(test, recon_reason_name(RECON_REASON_COUNT_DIFFERENCE), "count_difference");
    check_word(test, recon_undocumented_name(RECON_UNDOCUMENTED_SHIFT_PAY), "shift_pay");
    CHECK(test, recon_kind_from_name(core_str_from_cstr("cash"), &value) && value == RECON_CASH);
    CHECK(test, recon_reason_from_name(core_str_from_cstr("other_tax"), &value) && value == RECON_REASON_OTHER_TAX);
    CHECK(test, recon_undocumented_from_name(core_str_from_cstr("purchase"), &value) &&
                    value == RECON_UNDOCUMENTED_PURCHASE);
    CHECK_EQ_U64(test, recon_kind_name(0).len, 0);
    CHECK_EQ_U64(test, recon_reason_name(RECON_REASONS + 1).len, 0);
    CHECK_EQ_U64(test, recon_undocumented_name(RECON_UNDOCUMENTED_ALL).len, 0);
    CHECK(test, !recon_kind_from_name(core_str_from_cstr("Line"), &value));
    CHECK(test, !recon_reason_from_name(core_str_from_cstr(""), &value));
    CHECK(test, !recon_undocumented_from_name(core_str_from_cstr("shift pay"), &value));
}

static void t_every_word_round_trips(ctest_t *test) {
    uint8_t value, back = 0;
    for (value = 1; value <= RECON_REASONS; value++) {
        CHECK(test, recon_reason_from_name(recon_reason_name(value), &back) && back == value);
    }
    for (value = RECON_LINE; value <= RECON_REASON; value++) {
        CHECK(test, recon_kind_from_name(recon_kind_name(value), &back) && back == value);
    }
    for (value = RECON_UNDOCUMENTED_SHIFT_PAY; value <= RECON_UNDOCUMENTED_OTHER; value++) {
        CHECK(test, recon_undocumented_from_name(recon_undocumented_name(value), &back) && back == value);
    }
}

static void t_selectors_refuse_bad_input(ctest_t *test) {
    const recon_member_rec_t *members[1];
    uint32_t ids[1];
    recon_transit_t transit;
    recon_open_t open;
    int64_t sum = 0;
    CHECK(test, recon_match(NULL, 1) == NULL);
    CHECK_EQ_U64(test, recon_members(NULL, 1, members, 1), 0);
    CHECK_EQ_I64(test, recon_line_allocated(NULL, 1), 0);
    CHECK(test, !recon_line_matched(NULL, NULL, 1));
    CHECK(test, !recon_cash_matched(NULL, NULL, 1));
    CHECK(test, !recon_transit(NULL, NULL, NULL, 0, &transit));
    CHECK_EQ_U64(test, recon_matches_of(NULL, RECON_LINE, 1, ids, 1), 0);
    CHECK_EQ_U64(test, recon_month_unbalanced(NULL, 0), 0);
    CHECK(test, !recon_month_open_money(NULL, NULL, NULL, 0, &open));
    CHECK(test, !recon_reason_sum(NULL, 0, RECON_REASON_FEE, 0, &sum));
    CHECK_EQ_U64(test, recon_text(NULL, 1, RECON_TEXT_NOTE).len, 0);
}

static void t_the_reactor_ignores_missing_slices_and_facts(ctest_t *test) {
    const void *slices[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
    recon_member_t member = rcfx_member(0, RECON_LINE, 1, -100);
    ev_t command = rcfx_ev(RECON_ADD_MEMBER, &member, sizeof member), fact, out[1];
    rx_emit_t emit = {out, 0, 1};
    recon_react(slices, &command, &emit);
    CHECK_EQ_U64(test, emit.n, 0);
    fact = rcfx_ev(RECON_MEMBER_ADDED, &member, sizeof member);
    recon_react(NULL, &fact, &emit);
    recon_fold(NULL, &fact);
    CHECK_EQ_U64(test, emit.n, 0);
}

CTEST_SUITE("recon_layout",
    {"payloads_are_pinned", t_payloads_are_pinned},
    {"the_slice_and_the_reports_are_pinned", t_the_slice_and_the_reports_are_pinned},
    {"type_ids_follow_the_contract_table", t_type_ids_follow_the_contract_table},
    {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
    {"the_module_wires_one_fold_and_one_reactor", t_the_module_wires_one_fold_and_one_reactor},
    {"the_tool_words_name_kinds_reasons_and_classes", t_the_tool_words_name_kinds_reasons_and_classes},
    {"every_word_round_trips", t_every_word_round_trips},
    {"selectors_refuse_bad_input", t_selectors_refuse_bad_input},
    {"the_reactor_ignores_missing_slices_and_facts", t_the_reactor_ignores_missing_slices_and_facts})
