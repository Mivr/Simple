#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/recon/tests/recon_world.h"

enum { STEP_MATCHES = RECON_DRAFT_MAX / RECON_MATCH_MEMBERS_MAX };

static recon_draft draft;

static uint8_t step_add(const books_recon_member_added *member, const char *note) {
    recon_candidate candidate = world_candidate(member, note);
    books_recon_member_added fact;
    uint8_t problem = recon_member_check(world_reads(), &draft, &candidate, &fact);
    if (problem != RECON_VALID) return problem;
    return recon_draft_add(&draft, world_book(), &fact) ? WORLD_ACCEPTED : WORLD_NOTHING;
}

static uint8_t step(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return step_add(&member, NULL);
}

static void fold_step(void) {
    for (uint32_t position = 0; position < draft.count; position++) world_fold_member(&draft.member[position], NULL);
    recon_draft_clear(&draft);
}

static void begin(void) {
    world_setup();
    recon_draft_clear(&draft);
}

static void t_a_step_opens_matches_and_adds_to_them(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -24580), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -300), 2);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR), 1);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 24580), BOOKS_RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, draft.member[0].match, 1);
    CHECK_EQ_I64(test, draft.member[0].night, recon_world_day("2026-10-05"));
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 2, -300), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, draft.member[2].match, 2);
    CHECK_EQ_U64(test, draft.opened, 2);
    CHECK_EQ_U64(test, step(3, BOOKS_MEMBER_LINE, 2, -1), BOOKS_RECON_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, world_book()->n_matches, 0);
}

static void t_the_draft_counts_the_allocations_of_the_step(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -1000), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 1500, WORLD_EUR), 1);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -600), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -401), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -400), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 1000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(2, BOOKS_MEMBER_INVOICE, 1, 501), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, step(2, BOOKS_MEMBER_INVOICE, 1, 500), WORLD_ACCEPTED);
    fold_step();
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), -1000);
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 1500);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -1), BOOKS_RECON_REJECT_OVER);
}

static void t_a_subject_twice_in_one_drafted_match_is_refused(ctest_t *test) {
    books_recon_member_added fee = world_reason(1, BOOKS_REASON_FEE, 10);
    begin();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -1000), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 1500, WORLD_EUR), 1);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -1000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 500), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 490), BOOKS_RECON_REJECT_TWICE);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_LINE, 1, -1), BOOKS_RECON_REJECT_TWICE);
    CHECK_EQ_U64(test, step_add(&fee, NULL), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step_add(&fee, NULL), BOOKS_RECON_REJECT_TWICE);
}

static void t_one_note_per_match_counts_drafted_notes(ctest_t *test) {
    books_recon_member_added other = world_reason(1, BOOKS_REASON_OTHER, 10);
    books_recon_member_added owner = world_reason(1, BOOKS_REASON_OWNER, 20);
    begin();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -30), 1);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -30), WORLD_ACCEPTED);
    other.note_len = 5;
    owner.note_len = 5;
    CHECK_EQ_U64(test, step_add(&other, "First"), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step_add(&owner, "Again"), BOOKS_RECON_REJECT_BAD_FIELD);
    owner.note_len = 0;
    CHECK_EQ_U64(test, step_add(&owner, NULL), WORLD_ACCEPTED);
    fold_step();
    CHECK_EQ_U64(test, world_book()->pool_used, 5);
    CHECK(test, recon_match_of(world_book(), 1)->sum_cents == 0);
}

static void t_a_drafted_match_fills_at_32_members(ctest_t *test) {
    books_recon_member_added salary = world_reason(1, BOOKS_REASON_SALARY, 1);
    begin();
    CHECK_EQ_U64(test, world_cash("2026-10-10", LEDGER_SHARED_OUT, 100), 1);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_CASH, 1, -100), WORLD_ACCEPTED);
    for (uint32_t payee = 1; payee < RECON_MATCH_MEMBERS_MAX; payee++) {
        salary.payee = payee;
        CHECK_EQ_U64(test, step_add(&salary, NULL), WORLD_ACCEPTED);
    }
    salary.payee = RECON_MATCH_MEMBERS_MAX;
    CHECK_EQ_U64(test, step_add(&salary, NULL), BOOKS_RECON_REJECT_MATCH_FULL);
    fold_step();
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->n_members, RECON_MATCH_MEMBERS_MAX);
    CHECK_EQ_U64(test, world_book()->n_rejected, 0);
}

static void fill_step(ctest_t *test) {
    books_recon_member_added salary = world_reason(0, BOOKS_REASON_SALARY, 1);
    for (uint32_t match = 1; match <= STEP_MATCHES; match++) {
        CHECK_EQ_U64(test, world_cash("2026-10-10", LEDGER_SHARED_OUT, 100), match);
        CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_CASH, match, -100), WORLD_ACCEPTED);
        salary.match = match;
        for (uint32_t payee = 1; payee < RECON_MATCH_MEMBERS_MAX; payee++) {
            salary.payee = payee;
            CHECK_EQ_U64(test, step_add(&salary, NULL), WORLD_ACCEPTED);
        }
    }
}

static void t_the_draft_holds_1024_members(ctest_t *test) {
    books_recon_member_added extra = world_member(0, BOOKS_MEMBER_CASH, STEP_MATCHES + 1u, -100);
    begin();
    fill_step(test);
    CHECK_EQ_U64(test, draft.count, RECON_DRAFT_MAX);
    CHECK_EQ_U64(test, world_cash("2026-10-10", LEDGER_SHARED_OUT, 100), STEP_MATCHES + 1u);
    CHECK_EQ_U64(test, step_add(&extra, NULL), BOOKS_RECON_REJECT_FULL);
    CHECK(test, !recon_draft_add(&draft, world_book(), &draft.member[0]));
    fold_step();
    CHECK_EQ_U64(test, world_book()->n_members, RECON_DRAFT_MAX);
    CHECK_EQ_U64(test, world_book()->n_matches, STEP_MATCHES);
    CHECK_EQ_U64(test, step_add(&extra, NULL), WORLD_ACCEPTED);
}

static void t_a_step_folded_in_order_gives_the_checked_book(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-05", -24580), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR), 1);
    CHECK_EQ_U64(test, world_cash("2026-10-09", LEDGER_SHARED_OUT, 3250), 1);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_LINE, 1, -24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, step(0, BOOKS_MEMBER_CASH, 1, -3250), WORLD_ACCEPTED);
    fold_step();
    CHECK_EQ_U64(test, world_book()->n_matches, 2);
    CHECK_EQ_U64(test, world_book()->n_rejected, 0);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 1);
    CHECK_EQ_U64(test, step(1, BOOKS_MEMBER_INVOICE, 1, 1), BOOKS_RECON_REJECT_TWICE);
    CHECK_EQ_U64(test, step(2, BOOKS_MEMBER_INVOICE, 1, 1), BOOKS_RECON_REJECT_OVER);
}

static void close_every_month(ctest_t *test, recon_closed *closed) {
    for (int32_t day = recon_world_day("2000-01-01"); eutime_month_first(day) != 0; day = eutime_month_next(day)) {
        CHECK(test, recon_closed_add(closed, day));
    }
}

static void t_the_closed_list_keeps_each_month_once(ctest_t *test) {
    recon_closed *closed = world_closed();
    begin();
    CHECK(test, recon_closed_add(closed, recon_world_day("2026-10-17")));
    CHECK(test, recon_closed_add(closed, recon_world_day("2026-10-01")));
    CHECK_EQ_U64(test, closed->count, 1);
    CHECK(test, recon_closed_has(closed, recon_world_day("2026-10-31")));
    CHECK(test, !recon_closed_has(closed, recon_world_day("2026-11-01")));
    CHECK(test, !recon_closed_add(closed, 0));
    CHECK(test, !recon_closed_has(NULL, recon_world_day("2026-10-01")));
    close_every_month(test, closed);
    CHECK_EQ_U64(test, closed->count, RECON_CLOSED_CAP);
    CHECK(test, recon_closed_add(closed, recon_world_day("2099-12-31")));
    CHECK(test, !recon_closed_add(closed, recon_world_day("2100-01-01")));
    CHECK_EQ_U64(test, closed->count, RECON_CLOSED_CAP);
    recon_closed_clear(closed);
    CHECK_EQ_U64(test, closed->count, 0);
}

CTEST_SUITE("recon_draft",
    {"a_step_opens_matches_and_adds_to_them", t_a_step_opens_matches_and_adds_to_them},
    {"the_draft_counts_the_allocations_of_the_step", t_the_draft_counts_the_allocations_of_the_step},
    {"a_subject_twice_in_one_drafted_match_is_refused", t_a_subject_twice_in_one_drafted_match_is_refused},
    {"one_note_per_match_counts_drafted_notes", t_one_note_per_match_counts_drafted_notes},
    {"a_drafted_match_fills_at_32_members", t_a_drafted_match_fills_at_32_members},
    {"the_draft_holds_1024_members", t_the_draft_holds_1024_members},
    {"a_step_folded_in_order_gives_the_checked_book", t_a_step_folded_in_order_gives_the_checked_book},
    {"the_closed_list_keeps_each_month_once", t_the_closed_list_keeps_each_month_once})
