#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_bench.h"

static void t_the_module_folds_four_kinds_into_one_selector(ctest_t *test) {
    const ev_selector *selector = &recon_module.selectors[0];
    CHECK(test, strcmp(recon_module.name, "books.recon") == 0);
    CHECK_EQ_U64(test, recon_module.handler_count, 0);
    CHECK_EQ_U64(test, recon_module.read_count, 0);
    CHECK_EQ_U64(test, recon_module.selector_count, 1);
    CHECK_EQ_U64(test, recon_module.state_bytes, sizeof(recon_state));
    CHECK(test, strcmp(selector->name, "books.matches") == 0);
    CHECK_EQ_U64(test, selector->offset, 0);
    CHECK_EQ_U64(test, selector->bytes, sizeof(recon_matches));
    CHECK_EQ_U64(test, selector->fold_count, 4);
    CHECK_EQ_U64(test, selector->folds[0].kind, BOOKS_RECON_MEMBER_ADDED);
    CHECK_EQ_U64(test, selector->folds[1].kind, BOOKS_RECON_DISSOLVED);
    CHECK_EQ_U64(test, selector->folds[2].kind, BOOKS_RECON_TEXT_SET);
    CHECK_EQ_U64(test, selector->folds[3].kind, BOOKS_RECON_REJECTED);
}

static void t_the_matches_and_the_reports_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(recon_match), 32);
    CHECK_EQ_U64(test, sizeof(recon_member), 40);
    CHECK_EQ_U64(test, sizeof(recon_month), 8);
    CHECK_EQ_U64(test, offsetof(recon_matches, members), 524288);
    CHECK_EQ_U64(test, offsetof(recon_matches, texts), 2459520);
    CHECK_EQ_U64(test, offsetof(recon_matches, pool), 2721664);
    CHECK_EQ_U64(test, sizeof(recon_matches), RECON_MATCHES_BYTES);
    CHECK_EQ_U64(test, sizeof(recon_in_transit), 16);
    CHECK_EQ_U64(test, sizeof(recon_open), 40);
    CHECK_EQ_U64(test, sizeof(recon_line), 24);
}

static void check_word(ctest_t *test, core_str_t word, const char *expected) {
    CHECK_EQ_U64(test, word.len, strlen(expected));
    CHECK(test, word.ptr != NULL && memcmp(word.ptr, expected, word.len) == 0);
}

static void t_the_tool_words_name_kinds_reasons_and_classes(ctest_t *test) {
    uint8_t value = 0;
    check_word(test, recon_kind_name(BOOKS_MEMBER_LINE), "line");
    check_word(test, recon_kind_name(BOOKS_MEMBER_REASON), "reason");
    check_word(test, recon_reason_name(BOOKS_REASON_CARD_INCOME), "card_income");
    check_word(test, recon_reason_name(BOOKS_REASON_COUNT_DIFFERENCE), "count_difference");
    check_word(test, recon_undocumented_name(BOOKS_UNDOCUMENTED_SHIFT_PAY), "shift_pay");
    CHECK(test, recon_kind_from_name(core_str_from_cstr("cash"), &value) && value == BOOKS_MEMBER_CASH);
    CHECK(test, recon_reason_from_name(core_str_from_cstr("other_tax"), &value) && value == BOOKS_REASON_OTHER_TAX);
    CHECK(test, recon_undocumented_from_name(core_str_from_cstr("purchase"), &value) &&
                    value == BOOKS_UNDOCUMENTED_PURCHASE);
    CHECK_EQ_U64(test, recon_kind_name(0).len, 0);
    CHECK_EQ_U64(test, recon_reason_name(BOOKS_REASON_MAX + 1).len, 0);
    CHECK_EQ_U64(test, recon_undocumented_name(BOOKS_UNDOCUMENTED_ALL).len, 0);
    CHECK(test, !recon_kind_from_name(core_str_from_cstr("Line"), &value));
    CHECK(test, !recon_reason_from_name(core_str_from_cstr(""), &value));
    CHECK(test, !recon_undocumented_from_name(core_str_from_cstr("shift pay"), &value));
}

static void t_every_word_round_trips(ctest_t *test) {
    uint8_t back = 0;
    for (uint8_t value = 1; value <= BOOKS_REASON_MAX; value++) {
        CHECK(test, recon_reason_from_name(recon_reason_name(value), &back) && back == value);
    }
    for (uint8_t value = BOOKS_MEMBER_LINE; value <= BOOKS_MEMBER_REASON; value++) {
        CHECK(test, recon_kind_from_name(recon_kind_name(value), &back) && back == value);
    }
    for (uint8_t value = BOOKS_UNDOCUMENTED_SHIFT_PAY; value <= BOOKS_UNDOCUMENTED_OTHER; value++) {
        CHECK(test, recon_undocumented_from_name(recon_undocumented_name(value), &back) && back == value);
    }
}

static void t_selectors_refuse_bad_input(ctest_t *test) {
    const recon_member *members[1];
    uint32_t ids[1];
    recon_in_transit transit;
    recon_open open;
    recon_reason_filter filter = {.reason = BOOKS_REASON_FEE, .undocumented = 0};
    int64_t sum = 0;
    CHECK(test, recon_match_of(NULL, 1) == NULL);
    CHECK_EQ_U64(test, recon_members_of(NULL, 1, members, 1), 0);
    CHECK_EQ_I64(test, recon_line_allocated(NULL, 1), 0);
    CHECK(test, !recon_line_matched(NULL, NULL));
    CHECK(test, !recon_cash_matched(NULL, NULL, 1));
    CHECK(test, !recon_transit(NULL, 0, &transit));
    CHECK_EQ_U64(test, recon_matches_of(NULL, (recon_ref){.ref = 1, .kind = BOOKS_MEMBER_LINE}, ids, 1), 0);
    CHECK_EQ_U64(test, recon_month_unbalanced(NULL, 0), 0);
    CHECK(test, !recon_open_cash(NULL, NULL, 0, &open));
    CHECK(test, !recon_open_line(NULL, NULL, &open));
    CHECK(test, !recon_reason_sum(NULL, 0, filter, &sum));
    CHECK_EQ_U64(test, recon_text(NULL, 1, BOOKS_RECON_TEXT_NOTE).len, 0);
    CHECK(test, !recon_text_missing(NULL, 1, BOOKS_RECON_TEXT_NOTE));
}

static recon_draft draft;

static void t_checks_refuse_missing_reads(ctest_t *test) {
    books_recon_member_added member = world_member(0, BOOKS_MEMBER_LINE, 1, -100);
    recon_candidate candidate;
    recon_dissolving dissolving = world_dissolving(1, "Wrong");
    recon_reads reads;
    books_recon_member_added fact;
    world_setup();
    recon_draft_clear(&draft);
    candidate = world_candidate(&member, NULL);
    reads = *world_reads();
    reads.closed = NULL;
    CHECK_EQ_U64(test, recon_member_check(&reads, &draft, &candidate, &fact), RECON_UNCHECKED);
    CHECK_EQ_U64(test, recon_member_check(NULL, &draft, &candidate, &fact), RECON_UNCHECKED);
    CHECK_EQ_U64(test, recon_dissolve_check(&reads, &dissolving), RECON_UNCHECKED);
    reads = *world_reads();
    reads.ledger = NULL;
    CHECK_EQ_U64(test, recon_dissolve_check(&reads, &dissolving), RECON_UNCHECKED);
    CHECK_EQ_U64(test, recon_dissolve_check(world_reads(), NULL), RECON_UNCHECKED);
    CHECK_EQ_U64(test, recon_member_check(world_reads(), NULL, &candidate, &fact), RECON_UNCHECKED);
    CHECK_EQ_U64(test, world_book()->n_rejected, 0);
}

static bool opened(ctest_t *test) {
    evtest_rc result = recon_bench_open();
    CHECK_EQ_U64(test, result, EVTEST_OK);
    CHECK(test, recon_bench_book() != NULL);
    return result == EVTEST_OK && recon_bench_book() != NULL;
}

static void t_the_module_opens_in_the_kit(ctest_t *test) {
    uint32_t bytes = 0;
    if (!opened(test)) return;
    CHECK(test, evtest_state(&recon_bench_kit()->bench, "books.matches", &bytes) == recon_bench_book());
    CHECK_EQ_U64(test, bytes, sizeof(recon_matches));
    CHECK_EQ_U64(test, recon_bench_book()->n_matches, 0);
}

static bool logged_book(void) {
    books_recon_member_added line = world_member(0, BOOKS_MEMBER_LINE, 1, -24580);
    books_recon_member_added fee = world_reason(1, BOOKS_REASON_OTHER, 24580);
    world_setup();
    world_log_start();
    if (world_line(WORLD_MAIN, "2026-10-05", -24580) != 1 || world_add(&line) != WORLD_ACCEPTED) return false;
    fee.note_len = 9;
    if (world_add_note(&fee, "Bank cost") != WORLD_ACCEPTED) return false;
    if (world_add(&line) == WORLD_ACCEPTED) return false;
    return world_dissolve(1, "Wrong line") == WORLD_ACCEPTED;
}

static void t_facts_folded_through_the_kit_equal_direct_folds(ctest_t *test) {
    CHECK(test, logged_book());
    world_log_stop();
    CHECK(test, world_log_count() >= 4);
    if (!opened(test)) return;
    CHECK(test, bench_fold_log());
    CHECK(test, memcmp(recon_bench_book(), world_book(), sizeof(recon_matches)) == 0);
    CHECK_EQ_U64(test, recon_bench_book()->n_members, 2);
    CHECK(test, (recon_match_of(recon_bench_book(), 1)->flags & RECON_MATCH_DISSOLVED) != 0);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, logged_book());
    world_log_stop();
    if (!opened(test)) return;
    CHECK(test, bench_fold_log());
    CHECK(test, recon_bench_refold_same());
    CHECK_EQ_U64(test, recon_bench_book()->n_rejected, world_book()->n_rejected);
}

static void t_a_short_fact_is_refused_by_the_kit(ctest_t *test) {
    books_recon_member_added member = world_member(1, BOOKS_MEMBER_LINE, 1, -100);
    if (!opened(test)) return;
    CHECK(test, recon_bench_fold(BOOKS_RECON_MEMBER_ADDED, &member, 8) != EVTEST_OK);
    CHECK_EQ_U64(test, recon_bench_book()->n_members, 0);
    CHECK_EQ_U64(test, recon_bench_book()->n_rejected, 0);
}

CTEST_SUITE("recon_module",
    {"the_module_folds_four_kinds_into_one_selector", t_the_module_folds_four_kinds_into_one_selector},
    {"the_matches_and_the_reports_are_pinned", t_the_matches_and_the_reports_are_pinned},
    {"the_tool_words_name_kinds_reasons_and_classes", t_the_tool_words_name_kinds_reasons_and_classes},
    {"every_word_round_trips", t_every_word_round_trips},
    {"selectors_refuse_bad_input", t_selectors_refuse_bad_input},
    {"checks_refuse_missing_reads", t_checks_refuse_missing_reads},
    {"the_module_opens_in_the_kit", t_the_module_opens_in_the_kit},
    {"facts_folded_through_the_kit_equal_direct_folds", t_facts_folded_through_the_kit_equal_direct_folds},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state},
    {"a_short_fact_is_refused_by_the_kit", t_a_short_fact_is_refused_by_the_kit})
