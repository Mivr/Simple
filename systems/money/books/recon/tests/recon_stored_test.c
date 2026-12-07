#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static recon_matches before;

static const int64_t PAST_LIMIT_CENTS = 10000000001;

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static books_recon_member_added stored_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    member.night = recon_world_day("2026-10-05");
    return member;
}

static bool one_line_match(void) {
    world_setup();
    return world_line(WORLD_MAIN, "2026-10-05", -500) == 1 && add(0, BOOKS_MEMBER_LINE, 1, -500) == WORLD_ACCEPTED;
}

static void t_add_member_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    CHECK(test, one_line_match());
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 500, WORLD_EUR), 1);
    world_book()->n_members = UINT32_MAX;
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 500), BOOKS_RECON_REJECT_FULL);
    world_book()->n_members = 1;
    world_book()->n_matches = UINT32_MAX;
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_INVOICE, 1, 500), BOOKS_RECON_REJECT_NO_MONEY);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -100), 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -100), BOOKS_RECON_REJECT_FULL);
    CHECK_EQ_U64(test, world_book()->n_rejected, 3);
}

static void t_add_member_on_a_stored_pool_past_the_limit_is_refused(ctest_t *test) {
    books_recon_member_added other = world_reason(1, BOOKS_REASON_OTHER, 500);
    CHECK(test, one_line_match());
    world_book()->pool_used = UINT32_MAX;
    other.note_len = 4;
    CHECK_EQ_U64(test, world_add_note(&other, "Note"), BOOKS_RECON_REJECT_TEXTS_FULL);
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), BOOKS_RECON_REJECT_TEXTS_FULL);
    world_fold_text(1, BOOKS_RECON_TEXT_NOTE, "Note");
    CHECK_EQ_U64(test, world_book()->n_refused, 1);
    CHECK_EQ_U64(test, recon_text(world_book(), 1, BOOKS_RECON_TEXT_NOTE).len, 0);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    books_recon_member_added opening = stored_member(RECON_MATCHES_CAP + 1u, BOOKS_MEMBER_LINE, 1, -1);
    books_recon_member_added joining = stored_member(5, BOOKS_MEMBER_LINE, 1, -1);
    books_recon_member_added outside = stored_member(1, BOOKS_MEMBER_LINE, RECON_LINES_CAP + 1u, -1);
    books_recon_dissolved dissolved = world_dissolving(RECON_MATCHES_CAP + 1u, "Gone").dissolved;
    world_setup();
    world_book()->n_matches = RECON_MATCHES_CAP;
    world_book()->n_members = RECON_MEMBERS_CAP;
    world_book()->pool_used = RECON_POOL_BYTES;
    memcpy(&before, world_book(), sizeof before);
    world_fold_member(&opening, NULL);
    world_fold_member(&joining, NULL);
    world_fold_member(&outside, NULL);
    world_fold_dissolved(&dissolved, "Gone");
    world_fold_text(RECON_MATCHES_CAP + 1u, BOOKS_RECON_TEXT_NOTE, "Text");
    world_fold_text(1, BOOKS_RECON_TEXT_NOTE, "Text");
    before.n_rejected = 4;
    before.n_refused = 2;
    CHECK_EQ_MEM(test, world_book(), sizeof before, &before, sizeof before);
}

static void fold_amount(int64_t amount) {
    books_recon_member_added member = stored_member(1, BOOKS_MEMBER_LINE, 1, amount);
    world_fold_member(&member, NULL);
}

static void t_fold_on_a_stored_amount_past_the_limit_is_refused(ctest_t *test) {
    world_setup();
    memcpy(&before, world_book(), sizeof before);
    fold_amount(PAST_LIMIT_CENTS);
    fold_amount(-PAST_LIMIT_CENTS);
    fold_amount(INT64_MAX);
    fold_amount(INT64_MIN);
    before.n_rejected = 4;
    CHECK_EQ_MEM(test, world_book(), sizeof before, &before, sizeof before);
    fold_amount(-RECON_AMOUNT_MAX_CENTS);
    CHECK_EQ_U64(test, world_book()->n_members, 1);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), -RECON_AMOUNT_MAX_CENTS);
}

static void t_check_on_an_amount_past_the_limit_is_refused(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -500), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -PAST_LIMIT_CENTS), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, PAST_LIMIT_CENTS), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, INT64_MIN), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -500), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_book()->n_rejected, 3);
}

static void t_fold_on_a_stored_allocation_past_the_limit_is_refused(ctest_t *test) {
    world_setup();
    world_book()->line_allocated[0] = INT64_MAX;
    fold_amount(1);
    world_book()->line_allocated[0] = INT64_MIN;
    fold_amount(-1);
    CHECK_EQ_U64(test, world_book()->n_rejected, 2);
    CHECK_EQ_U64(test, world_book()->n_members, 0);
    fold_amount(1);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), INT64_MIN + 1);
}

static void t_check_on_a_stored_allocation_past_the_limit_is_refused(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -500), 1);
    world_book()->line_allocated[0] = INT64_MIN;
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -1), BOOKS_RECON_REJECT_OVER);
    world_book()->line_allocated[0] = INT64_MAX;
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -1), BOOKS_RECON_REJECT_OVER);
}

static void t_dissolve_on_a_stored_allocation_past_the_limit_saturates(ctest_t *test) {
    CHECK(test, one_line_match());
    world_book()->line_allocated[0] = INT64_MAX - 2;
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), INT64_MAX);
    CHECK(test, one_line_match());
    world_book()->members[0].amount_cents = INT64_MIN;
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), -500);
}

static void t_a_stored_list_index_past_the_members_is_not_followed(ctest_t *test) {
    const recon_member *members[4];
    CHECK(test, one_line_match());
    world_book()->matches[0].first = UINT32_MAX;
    world_book()->matches[0].last = UINT32_MAX;
    CHECK_EQ_U64(test, recon_members_of(world_book(), 1, members, 4), 0);
    fold_amount(-1);
    CHECK_EQ_U64(test, world_book()->n_rejected, 1);
    world_book()->matches[0].first = 1;
    world_book()->members[0].next = 1;
    CHECK_EQ_U64(test, recon_members_of(world_book(), 1, members, 4), 1);
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong"), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), 0);
}

static void t_stored_counts_past_the_arrays_are_read_as_the_arrays(ctest_t *test) {
    uint32_t ids[2];
    recon_in_transit transit;
    recon_reason_filter filter = {.reason = BOOKS_REASON_FEE, .undocumented = 0};
    int64_t sum = 0;
    CHECK(test, one_line_match());
    world_book()->n_matches = UINT32_MAX;
    world_book()->n_members = UINT32_MAX;
    world_book()->n_months = UINT32_MAX;
    world_book()->pool_used = UINT32_MAX;
    CHECK(test, recon_match_of(world_book(), RECON_MATCHES_CAP) != NULL);
    CHECK(test, recon_match_of(world_book(), RECON_MATCHES_CAP + 1u) == NULL);
    CHECK_EQ_U64(test, recon_matches_of(world_book(), (recon_ref){.ref = 1, .kind = BOOKS_MEMBER_LINE}, ids, 2), 1);
    CHECK(test, recon_transit(world_book(), recon_world_day("2026-10-01"), &transit));
    CHECK(test, recon_reason_sum(world_book(), recon_world_day("2026-10-01"), filter, &sum));
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 1);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-11-01")), 0);
}

static void t_a_stored_text_past_the_pool_reads_as_empty(ctest_t *test) {
    CHECK(test, one_line_match());
    world_book()->texts[0][0] = (recon_text_ref){.start = RECON_POOL_BYTES - 1u, .length = 10, .state = RECON_TEXT_STORED};
    CHECK_EQ_U64(test, recon_text(world_book(), 1, BOOKS_RECON_TEXT_NOTE).len, 0);
    world_book()->texts[0][0] = (recon_text_ref){.start = UINT32_MAX, .length = 255, .state = RECON_TEXT_STORED};
    CHECK_EQ_U64(test, recon_text(world_book(), 1, BOOKS_RECON_TEXT_NOTE).len, 0);
    world_book()->texts[0][0] = (recon_text_ref){.start = 0, .length = 4, .state = 200};
    CHECK_EQ_U64(test, recon_text(world_book(), 1, BOOKS_RECON_TEXT_NOTE).len, 0);
    CHECK(test, !recon_text_missing(world_book(), 1, BOOKS_RECON_TEXT_NOTE));
}

static void stored_row(uint32_t index, uint32_t match, uint8_t kind, int64_t amount) {
    world_book()->members[index - 1u] = (recon_member){.match = match, .next = 0, .amount_cents = amount,
                                                       .kind = kind, .reason = BOOKS_REASON_OWN_TRANSFER};
    if (kind != BOOKS_MEMBER_REASON) world_book()->members[index - 1u].reason = 0;
    if (kind != BOOKS_MEMBER_REASON) world_book()->members[index - 1u].ref = 1;
}

static void stored_match(uint32_t match, uint32_t first, uint32_t last) {
    world_book()->matches[match - 1u] = (recon_match){.month_day = recon_world_day("2026-10-01"),
                                                      .n_members = (uint16_t)(last - first + 1u),
                                                      .flags = RECON_MATCH_BALANCED, .first = first, .last = last};
    for (uint32_t index = first; index < last; index++) world_book()->members[index - 1u].next = index + 1u;
}

static void t_reason_sum_on_stored_amounts_past_the_limit_is_refused(ctest_t *test) {
    recon_reason_filter filter = {.reason = BOOKS_REASON_OWN_TRANSFER, .undocumented = 0};
    int64_t sum = 0;
    world_setup();
    stored_row(1, 1, BOOKS_MEMBER_REASON, INT64_MAX);
    stored_row(2, 2, BOOKS_MEMBER_REASON, INT64_MAX);
    stored_match(1, 1, 1);
    stored_match(2, 2, 2);
    world_book()->n_matches = 2;
    world_book()->n_members = 2;
    CHECK(test, !recon_reason_sum(world_book(), recon_world_day("2026-10-01"), filter, &sum));
    world_book()->members[1].amount_cents = INT64_MIN;
    CHECK(test, recon_reason_sum(world_book(), recon_world_day("2026-10-01"), filter, &sum));
    CHECK_EQ_I64(test, sum, -1);
}

static void t_transit_on_stored_amounts_past_the_limit_is_refused(ctest_t *test) {
    recon_in_transit transit;
    world_setup();
    stored_row(1, 1, BOOKS_MEMBER_LINE, INT64_MAX);
    stored_row(2, 1, BOOKS_MEMBER_REASON, INT64_MAX);
    stored_row(3, 1, BOOKS_MEMBER_REASON, 1);
    stored_row(4, 2, BOOKS_MEMBER_LINE, INT64_MAX);
    stored_row(5, 2, BOOKS_MEMBER_REASON, INT64_MIN);
    stored_row(6, 3, BOOKS_MEMBER_LINE, INT64_MAX);
    stored_row(7, 3, BOOKS_MEMBER_LINE, 1);
    stored_row(8, 3, BOOKS_MEMBER_REASON, 5);
    stored_row(9, 4, BOOKS_MEMBER_LINE, INT64_MAX);
    stored_row(10, 4, BOOKS_MEMBER_REASON, 7);
    stored_row(11, 5, BOOKS_MEMBER_LINE, 1);
    stored_row(12, 5, BOOKS_MEMBER_REASON, 9);
    stored_match(1, 1, 3);
    stored_match(2, 4, 5);
    stored_match(3, 6, 8);
    stored_match(4, 9, 10);
    world_book()->n_matches = 4;
    world_book()->n_members = 12;
    CHECK(test, recon_transit(world_book(), recon_world_day("2026-10-01"), &transit));
    CHECK_EQ_U64(test, transit.count, 1);
    CHECK_EQ_I64(test, transit.euro_cents, INT64_MAX);
    stored_match(5, 11, 12);
    world_book()->n_matches = 5;
    CHECK(test, !recon_transit(world_book(), recon_world_day("2026-10-01"), &transit));
}

CTEST_SUITE("recon_stored",
    {"add_member_on_a_stored_count_past_the_limit_is_refused_full",
     t_add_member_on_a_stored_count_past_the_limit_is_refused_full},
    {"add_member_on_a_stored_pool_past_the_limit_is_refused", t_add_member_on_a_stored_pool_past_the_limit_is_refused},
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"fold_on_a_stored_amount_past_the_limit_is_refused", t_fold_on_a_stored_amount_past_the_limit_is_refused},
    {"check_on_an_amount_past_the_limit_is_refused", t_check_on_an_amount_past_the_limit_is_refused},
    {"fold_on_a_stored_allocation_past_the_limit_is_refused", t_fold_on_a_stored_allocation_past_the_limit_is_refused},
    {"check_on_a_stored_allocation_past_the_limit_is_refused",
     t_check_on_a_stored_allocation_past_the_limit_is_refused},
    {"dissolve_on_a_stored_allocation_past_the_limit_saturates",
     t_dissolve_on_a_stored_allocation_past_the_limit_saturates},
    {"a_stored_list_index_past_the_members_is_not_followed", t_a_stored_list_index_past_the_members_is_not_followed},
    {"stored_counts_past_the_arrays_are_read_as_the_arrays", t_stored_counts_past_the_arrays_are_read_as_the_arrays},
    {"a_stored_text_past_the_pool_reads_as_empty", t_a_stored_text_past_the_pool_reads_as_empty},
    {"reason_sum_on_stored_amounts_past_the_limit_is_refused",
     t_reason_sum_on_stored_amounts_past_the_limit_is_refused},
    {"transit_on_stored_amounts_past_the_limit_is_refused", t_transit_on_stored_amounts_past_the_limit_is_refused})
