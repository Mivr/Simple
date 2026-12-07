#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

enum {
    MEMBERS_PER_MATCH = 32,
    FULL_MATCHES = RECON_MEMBERS_CAP / MEMBERS_PER_MATCH,
    NOTES = RECON_POOL_BYTES / RECON_NOTE_MAX
};

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static void fold_fact(const books_recon_member_added *member) {
    world_fold_member(member, NULL);
}

static void fold_money(uint32_t match, uint32_t entry, uint8_t note_len) {
    books_recon_member_added member = world_member(match, BOOKS_MEMBER_CASH, entry, -1);
    member.night = recon_world_day("2026-10-10");
    member.note_len = note_len;
    fold_fact(&member);
}

static void fold_reason(uint32_t match, int32_t night) {
    books_recon_member_added member = world_reason(match, BOOKS_REASON_OTHER, 1);
    member.night = night;
    fold_fact(&member);
}

static bool world(void) {
    world_setup();
    return world_cash("2026-10-10", LEDGER_SHARED_OUT, 100000) == 1 &&
           world_cash("2026-10-11", LEDGER_SHARED_OUT, 100000) == 2 &&
           world_line(WORLD_MAIN, "2026-10-12", -100000) == 1;
}

static void t_a_match_holds_32_members(ctest_t *test) {
    books_recon_member_added salary = world_reason(1, BOOKS_REASON_SALARY, 1);
    uint32_t payee;
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -100000), WORLD_ACCEPTED);
    for (payee = 1; payee < MEMBERS_PER_MATCH; payee++) {
        salary.payee = payee;
        CHECK_EQ_U64(test, world_add(&salary), WORLD_ACCEPTED);
    }
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->n_members, MEMBERS_PER_MATCH);
    salary.payee = MEMBERS_PER_MATCH;
    CHECK_EQ_U64(test, world_add(&salary), BOOKS_RECON_REJECT_MATCH_FULL);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_CASH, 1, -1), BOOKS_RECON_REJECT_MATCH_FULL);
    fold_reason(1, 77);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->n_members, MEMBERS_PER_MATCH);
    CHECK_EQ_U64(test, world_book()->n_rejected, 3);
}

static void t_a_subject_is_held_by_at_most_255_live_matches(ctest_t *test) {
    uint32_t entry;
    world_setup();
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 100000, WORLD_EUR), 1);
    for (entry = 1; entry <= RECON_SUBJECT_MATCHES_MAX + 1u; entry++) {
        CHECK_EQ_U64(test, world_cash("2026-10-10", LEDGER_SHARED_OUT, 100), entry);
        CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, entry, -100), WORLD_ACCEPTED);
    }
    for (entry = 1; entry <= RECON_SUBJECT_MATCHES_MAX; entry++) {
        CHECK_EQ_U64(test, add(entry, BOOKS_MEMBER_INVOICE, 1, 1), WORLD_ACCEPTED);
    }
    CHECK_EQ_U64(test, world_book()->invoice_unbalanced[0], RECON_SUBJECT_MATCHES_MAX);
    CHECK_EQ_U64(test, add(RECON_SUBJECT_MATCHES_MAX + 1u, BOOKS_MEMBER_INVOICE, 1, 1), BOOKS_RECON_REJECT_FULL);
    CHECK_EQ_U64(test, world_dissolve(7, "Wrong"), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_book()->invoice_unbalanced[0], RECON_SUBJECT_MATCHES_MAX - 1u);
    CHECK_EQ_U64(test, add(RECON_SUBJECT_MATCHES_MAX + 1u, BOOKS_MEMBER_INVOICE, 1, 1), WORLD_ACCEPTED);
}

static void t_the_match_table_holds_16384_matches(ctest_t *test) {
    uint32_t match;
    CHECK(test, world());
    for (match = 1; match <= RECON_MATCHES_CAP; match++) fold_money(match, 1, 0);
    CHECK_EQ_U64(test, world_book()->n_matches, RECON_MATCHES_CAP);
    fold_money(RECON_MATCHES_CAP + 1u, 1, 0);
    CHECK_EQ_U64(test, world_book()->n_matches, RECON_MATCHES_CAP);
    CHECK_EQ_U64(test, world_book()->n_rejected, 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 2, -5), BOOKS_RECON_REJECT_FULL);
    CHECK_EQ_U64(test, add(RECON_MATCHES_CAP, BOOKS_MEMBER_CASH, 2, -5), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), RECON_MATCHES_CAP);
}

static void t_the_member_table_holds_40960_members(ctest_t *test) {
    uint32_t match;
    int32_t night;
    CHECK(test, world());
    for (match = 1; match <= FULL_MATCHES; match++) {
        fold_money(match, 1, 0);
        for (night = 1; night < MEMBERS_PER_MATCH; night++) fold_reason(match, night);
    }
    CHECK_EQ_U64(test, world_book()->n_members, RECON_MEMBERS_CAP);
    CHECK_EQ_U64(test, world_book()->n_matches, FULL_MATCHES);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_CASH, 2, -5), BOOKS_RECON_REJECT_FULL);
    fold_money(FULL_MATCHES + 1u, 2, 0);
    CHECK_EQ_U64(test, world_book()->n_matches, FULL_MATCHES);
    CHECK_EQ_U64(test, world_book()->n_rejected, 2);
    CHECK_EQ_U64(test, world_dissolve(1, "Too long"), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, recon_cash_allocated(world_book(), 1), -(int64_t)(FULL_MATCHES - 1u));
}

static void t_the_text_pool_refuses_what_it_cannot_hold(ctest_t *test) {
    books_recon_member_added other = world_reason(NOTES + 1u, BOOKS_REASON_OTHER, 1);
    recon_dissolving dissolve = world_dissolving(NOTES + 1u, "x");
    uint32_t match;
    CHECK(test, world());
    for (match = 1; match <= NOTES; match++) fold_money(match, 1, RECON_NOTE_MAX);
    CHECK_EQ_U64(test, world_book()->pool_used, NOTES * (uint32_t)RECON_NOTE_MAX);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -100), WORLD_ACCEPTED);
    other.note_len = RECON_NOTE_MAX;
    CHECK_EQ_U64(test, world_add(&other), BOOKS_RECON_REJECT_TEXTS_FULL);
    other.note_len = (uint8_t)(RECON_POOL_BYTES - NOTES * (uint32_t)RECON_NOTE_MAX);
    CHECK_EQ_U64(test, world_add(&other), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_book()->pool_used, RECON_POOL_BYTES);
    CHECK_EQ_U64(test, world_dissolve_as(&dissolve), BOOKS_RECON_REJECT_TEXTS_FULL);
    fold_money(NOTES + 2u, 1, 5);
    CHECK_EQ_U64(test, world_book()->n_refused, 1);
}

static void t_month_rows_stay_ascending(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-12-01", -100), 1);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-01", -100), 2);
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-11-01", -100), 3);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 2, -100), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 3, -50), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 3, -50), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_book()->n_months, 3);
    CHECK_EQ_I64(test, world_book()->months[0].month_day, recon_world_day("2026-10-01"));
    CHECK_EQ_I64(test, world_book()->months[1].month_day, recon_world_day("2026-11-01"));
    CHECK_EQ_I64(test, world_book()->months[2].month_day, recon_world_day("2026-12-01"));
    CHECK_EQ_U64(test, world_book()->months[1].unbalanced, 2);
}

CTEST_SUITE("recon_capacity",
    {"a_match_holds_32_members", t_a_match_holds_32_members},
    {"a_subject_is_held_by_at_most_255_live_matches", t_a_subject_is_held_by_at_most_255_live_matches},
    {"the_match_table_holds_16384_matches", t_the_match_table_holds_16384_matches},
    {"the_member_table_holds_40960_members", t_the_member_table_holds_40960_members},
    {"the_text_pool_refuses_what_it_cannot_hold", t_the_text_pool_refuses_what_it_cannot_hold},
    {"month_rows_stay_ascending", t_month_rows_stay_ascending})
