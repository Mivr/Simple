#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

enum {
    MEMBERS_PER_MATCH = 32,
    FULL_MATCHES = RECON_MEMBERS_CAP / MEMBERS_PER_MATCH,
    NOTES = RECON_POOL_BYTES / RECON_NOTE_MAX
};

static rcfx_world_t g_world;

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member = rcfx_member(match, kind, ref, amount);
    return rcfx_add(&g_world, &member);
}

static void fold_fact(const recon_member_t *member) {
    ev_t fact = rcfx_ev(RECON_MEMBER_ADDED, member, sizeof *member);
    recon_fold(&g_world.recon, &fact);
}

static void fold_money(uint32_t match, uint32_t entry, uint8_t note_len) {
    recon_member_t member = rcfx_member(match, RECON_CASH, entry, -1);
    member.night = rcfx_day("2026-10-10");
    member.note_len = note_len;
    fold_fact(&member);
}

static void fold_reason(uint32_t match, int32_t night) {
    recon_member_t member = rcfx_reason(match, RECON_REASON_OTHER, 1);
    member.night = night;
    fold_fact(&member);
}

static bool world(void) {
    return rcfx_setup(&g_world) && rcfx_cash(&g_world, "2026-10-10", LEDGER_OUT, 100000) == 1 &&
           rcfx_cash(&g_world, "2026-10-11", LEDGER_OUT, 100000) == 2 &&
           rcfx_line(&g_world, RCFX_MAIN, "2026-10-12", -100000) == 1;
}

static void t_a_match_holds_32_members(ctest_t *test) {
    recon_member_t salary = rcfx_reason(1, RECON_REASON_SALARY, 1);
    uint32_t payee;
    CHECK(test, world());
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -100000), RCFX_ACCEPTED);
    for (payee = 1; payee < MEMBERS_PER_MATCH; payee++) {
        salary.payee = payee;
        CHECK_EQ_U64(test, rcfx_add(&g_world, &salary), RCFX_ACCEPTED);
    }
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->n_members, MEMBERS_PER_MATCH);
    salary.payee = MEMBERS_PER_MATCH;
    CHECK_EQ_U64(test, rcfx_add(&g_world, &salary), RECON_REJECT_MATCH_FULL);
    CHECK_EQ_U64(test, add(1, RECON_CASH, 1, -1), RECON_REJECT_MATCH_FULL);
    fold_reason(1, 77);
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->n_members, MEMBERS_PER_MATCH);
    CHECK_EQ_U64(test, g_world.recon.n_rejected, 3);
}

static void t_a_subject_is_held_by_at_most_255_live_matches(ctest_t *test) {
    uint32_t entry;
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 100000, RCFX_EUR), 1);
    for (entry = 1; entry <= RECON_SUBJECT_MATCHES_MAX + 1u; entry++) {
        CHECK_EQ_U64(test, rcfx_cash(&g_world, "2026-10-10", LEDGER_OUT, 100), entry);
        CHECK_EQ_U64(test, add(0, RECON_CASH, entry, -100), RCFX_ACCEPTED);
    }
    for (entry = 1; entry <= RECON_SUBJECT_MATCHES_MAX; entry++) {
        CHECK_EQ_U64(test, add(entry, RECON_INVOICE, 1, 1), RCFX_ACCEPTED);
    }
    CHECK_EQ_U64(test, g_world.recon.invoice_unbalanced[0], RECON_SUBJECT_MATCHES_MAX);
    CHECK_EQ_U64(test, add(RECON_SUBJECT_MATCHES_MAX + 1u, RECON_INVOICE, 1, 1), RECON_REJECT_FULL);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 7, "Wrong"), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, g_world.recon.invoice_unbalanced[0], RECON_SUBJECT_MATCHES_MAX - 1u);
    CHECK_EQ_U64(test, add(RECON_SUBJECT_MATCHES_MAX + 1u, RECON_INVOICE, 1, 1), RCFX_ACCEPTED);
}

static void t_the_match_table_holds_16384_matches(ctest_t *test) {
    uint32_t match;
    CHECK(test, world());
    for (match = 1; match <= RECON_MATCHES_CAP; match++) fold_money(match, 1, 0);
    CHECK_EQ_U64(test, g_world.recon.n_matches, RECON_MATCHES_CAP);
    fold_money(RECON_MATCHES_CAP + 1u, 1, 0);
    CHECK_EQ_U64(test, g_world.recon.n_matches, RECON_MATCHES_CAP);
    CHECK_EQ_U64(test, g_world.recon.n_rejected, 1);
    CHECK_EQ_U64(test, add(0, RECON_CASH, 2, -5), RECON_REJECT_FULL);
    CHECK_EQ_U64(test, add(RECON_MATCHES_CAP, RECON_CASH, 2, -5), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")), RECON_MATCHES_CAP);
}

static void t_the_member_table_holds_40960_members(ctest_t *test) {
    uint32_t match;
    int32_t night;
    CHECK(test, world());
    for (match = 1; match <= FULL_MATCHES; match++) {
        fold_money(match, 1, 0);
        for (night = 1; night < MEMBERS_PER_MATCH; night++) fold_reason(match, night);
    }
    CHECK_EQ_U64(test, g_world.recon.n_members, RECON_MEMBERS_CAP);
    CHECK_EQ_U64(test, g_world.recon.n_matches, FULL_MATCHES);
    CHECK_EQ_U64(test, add(0, RECON_CASH, 2, -5), RECON_REJECT_FULL);
    fold_money(FULL_MATCHES + 1u, 2, 0);
    CHECK_EQ_U64(test, g_world.recon.n_matches, FULL_MATCHES);
    CHECK_EQ_U64(test, g_world.recon.n_rejected, 2);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 1, "Too long"), RCFX_ACCEPTED);
    CHECK_EQ_I64(test, recon_cash_allocated(&g_world.recon, 1), -(int64_t)(FULL_MATCHES - 1u));
}

static void t_the_text_pool_refuses_what_it_cannot_hold(ctest_t *test) {
    recon_member_t other = rcfx_reason(NOTES + 1u, RECON_REASON_OTHER, 1);
    recon_dissolve_t dissolve = rcfx_dissolution(NOTES + 1u, "x");
    ev_t out[RCFX_FACTS_CAP];
    uint32_t match;
    CHECK(test, world());
    for (match = 1; match <= NOTES; match++) fold_money(match, 1, RECON_NOTE_MAX);
    CHECK_EQ_U64(test, g_world.recon.pool_used, NOTES * (uint32_t)RECON_NOTE_MAX);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -100), RCFX_ACCEPTED);
    other.note_len = RECON_NOTE_MAX;
    CHECK_EQ_U64(test, rcfx_add(&g_world, &other), RECON_REJECT_TEXTS_FULL);
    other.note_len = (uint8_t)(RECON_POOL_BYTES - NOTES * (uint32_t)RECON_NOTE_MAX);
    CHECK_EQ_U64(test, rcfx_add(&g_world, &other), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, g_world.recon.pool_used, RECON_POOL_BYTES);
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_DISSOLVE, &dissolve, sizeof dissolve, out), 1);
    CHECK_EQ_U64(test, rcfx_rejected(&out[0]).reason, RECON_REJECT_TEXTS_FULL);
    fold_money(NOTES + 2u, 1, 5);
    CHECK_EQ_U64(test, g_world.recon.n_refused, 1);
}

static void t_month_rows_stay_ascending(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-12-01", -100), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-01", -100), 2);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-11-01", -100), 3);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 2, -100), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 3, -50), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 3, -50), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, g_world.recon.n_months, 3);
    CHECK_EQ_I64(test, g_world.recon.months[0].month_day, rcfx_day("2026-10-01"));
    CHECK_EQ_I64(test, g_world.recon.months[1].month_day, rcfx_day("2026-11-01"));
    CHECK_EQ_I64(test, g_world.recon.months[2].month_day, rcfx_day("2026-12-01"));
    CHECK_EQ_U64(test, g_world.recon.months[1].unbalanced, 2);
}

CTEST_SUITE("recon_capacity",
    {"a_match_holds_32_members", t_a_match_holds_32_members},
    {"a_subject_is_held_by_at_most_255_live_matches", t_a_subject_is_held_by_at_most_255_live_matches},
    {"the_match_table_holds_16384_matches", t_the_match_table_holds_16384_matches},
    {"the_member_table_holds_40960_members", t_the_member_table_holds_40960_members},
    {"the_text_pool_refuses_what_it_cannot_hold", t_the_text_pool_refuses_what_it_cannot_hold},
    {"month_rows_stay_ascending", t_month_rows_stay_ascending})
