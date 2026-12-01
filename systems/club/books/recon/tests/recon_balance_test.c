#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

static rcfx_world_t g_world;

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member = rcfx_member(match, kind, ref, amount);
    return rcfx_add(&g_world, &member);
}

static bool balanced(uint32_t match) {
    const recon_match_t *record = recon_match(&g_world.recon, match);
    return record != NULL && (record->flags & RECON_MATCH_BALANCED) != 0 && record->sum_cents == 0;
}

static bool line_matched(uint32_t line) {
    return recon_line_matched(&g_world.recon, &g_world.book, line);
}

static void t_a_leva_line_is_allocated_by_its_rounded_euro_value(ctest_t *test) {
    int64_t euro = 0;
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_LEVA, "2026-10-06", -48075), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 24580, RCFX_EUR), 1);
    CHECK(test, bankbook_line_euro(&g_world.book, 1, &euro));
    CHECK_EQ_I64(test, euro, -24580);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -48075), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -24581), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -24580), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 24580), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_line_allocated(&g_world.recon, 1), -24580);
}

static void t_a_leva_invoice_paid_from_a_euro_account(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-06", -24580), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 48075, RCFX_BGN), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -24580), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 24581), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 24580), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
}

static void t_halves_rounded_apart_need_a_reason_for_the_cent(ctest_t *test) {
    recon_member_t rounding = rcfx_reason(1, RECON_REASON_OTHER, 1);
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_LEVA, "2026-10-06", -101), 1);
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_LEVA, "2026-10-07", -101), 2);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 202, RCFX_BGN), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -52), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_LINE, 2, -52), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 104), RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 103), RCFX_ACCEPTED);
    CHECK(test, !balanced(1) && !line_matched(1) && !line_matched(2));
    CHECK_EQ_I64(test, recon_match(&g_world.recon, 1)->sum_cents, -1);
    rounding.note_len = 8;
    CHECK_EQ_U64(test, rcfx_add(&g_world, &rounding), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1) && line_matched(2));
}

static void t_a_currency_without_a_euro_rate_is_never_matched(ctest_t *test) {
    recon_open_t open;
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_DOLLAR, "2026-10-06", -5000), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -5000), RECON_REJECT_NOT_USABLE);
    CHECK(test, !line_matched(1));
    CHECK(test, recon_month_open_money(&g_world.recon, &g_world.book, &g_world.ledger, rcfx_day("2026-10-01"), &open));
    CHECK_EQ_U64(test, open.lines, 1);
    CHECK_EQ_I64(test, open.lines_cents, 0);
    CHECK_EQ_U64(test, open.first_line, 1);
}

static void t_a_line_split_over_two_matches_is_matched_when_both_balance(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-06", -100000), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 40000, RCFX_EUR), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 60000, RCFX_EUR), 2);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -40000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 40000), RCFX_ACCEPTED);
    CHECK(test, !line_matched(1));
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -60000), RCFX_ACCEPTED);
    CHECK_EQ_I64(test, recon_line_allocated(&g_world.recon, 1), -100000);
    CHECK_EQ_U64(test, g_world.recon.line_unbalanced[0], 1);
    CHECK(test, !line_matched(1));
    CHECK_EQ_U64(test, add(2, RECON_INVOICE, 2, 60000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, g_world.recon.line_unbalanced[0], 0);
    CHECK(test, line_matched(1));
}

static void t_a_partial_payment_leaves_the_invoice_open(ctest_t *test) {
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-06", -30000), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 50000, RCFX_EUR), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -30000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(1, RECON_INVOICE, 1, 30000), RCFX_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 30000);
    CHECK(test, recon_invoice_allocated(&g_world.recon, 1) != invoices_gross_cents(&g_world.invoices, 1));
}

static void t_dissolving_restores_allocations_and_counts(ctest_t *test) {
    uint32_t ids[2];
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-06", -30000), 1);
    CHECK_EQ_U64(test, rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 30000, RCFX_EUR), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -30000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-17")), 1);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 1, "Wrong invoice"), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")), 0);
    CHECK_EQ_I64(test, recon_line_allocated(&g_world.recon, 1), 0);
    CHECK_EQ_U64(test, g_world.recon.line_unbalanced[0], 0);
    CHECK_EQ_U64(test, recon_match(&g_world.recon, 1)->dissolved_by, RCFX_PERSON);
    CHECK_EQ_U64(test, recon_matches_of(&g_world.recon, RECON_LINE, 1, ids, 2), 0);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -30000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, add(2, RECON_INVOICE, 1, 30000), RCFX_ACCEPTED);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 2, "Paid twice"), RCFX_ACCEPTED);
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 0);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")), 0);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 2, "Again"), RECON_REJECT_DISSOLVED);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 3, "Unknown"), RECON_REJECT_UNKNOWN);
}

static void t_a_dissolve_needs_who_when_and_why(ctest_t *test) {
    recon_dissolve_t decision = rcfx_dissolution(1, "Wrong");
    ev_t out[RCFX_FACTS_CAP];
    CHECK(test, rcfx_setup(&g_world));
    CHECK_EQ_U64(test, rcfx_line(&g_world, RCFX_MAIN, "2026-10-06", -300), 1);
    CHECK_EQ_U64(test, add(0, RECON_LINE, 1, -300), RCFX_ACCEPTED);
    decision.person = 0;
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_DISSOLVE, &decision, sizeof decision, out), 1);
    CHECK_EQ_U64(test, rcfx_rejected(&out[0]).reason, RECON_REJECT_BAD_FIELD);
    decision = rcfx_dissolution(1, "");
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_DISSOLVE, &decision, sizeof decision, out), 1);
    CHECK_EQ_U64(test, rcfx_rejected(&out[0]).reason, RECON_REJECT_BAD_FIELD);
    decision = rcfx_dissolution(1, "Wrong");
    decision.reserved[6] = 1;
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_DISSOLVE, &decision, sizeof decision, out), 1);
    CHECK_EQ_U64(test, rcfx_rejected(&out[0]).reason, RECON_REJECT_BAD_FIELD);
    decision = rcfx_dissolution(1, "Wrong");
    decision.decided_utc = -1;
    CHECK_EQ_U64(test, rcfx_run(&g_world, RECON_DISSOLVE, &decision, sizeof decision, out), 1);
    CHECK_EQ_U64(test, rcfx_rejected(&out[0]).reason, RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, rcfx_rejected(&out[0]).match, 1);
}

static uint8_t scanned_unbalanced(uint8_t kind, uint32_t ref) {
    uint32_t position, count = 0;
    for (position = 0; position < g_world.recon.n_members; position++) {
        const recon_member_rec_t *member = &g_world.recon.members[position];
        const recon_match_t *match = recon_match(&g_world.recon, member->match);
        if (member->kind != kind || member->ref != ref) continue;
        if ((match->flags & RECON_MATCH_DISSOLVED) == 0 && match->sum_cents != 0) count++;
    }
    return (uint8_t)count;
}

static void build_mixed_matches(void) {
    uint32_t line;
    for (line = 1; line <= 4; line++) {
        if (rcfx_line(&g_world, RCFX_MAIN, "2026-10-08", -1000) != line) return;
    }
    rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 3000, RCFX_EUR);
    rcfx_cash(&g_world, "2026-10-08", LEDGER_OUT, 700);
    add(0, RECON_LINE, 1, -1000);
    add(1, RECON_INVOICE, 1, 1000);
    add(0, RECON_LINE, 2, -500);
    add(2, RECON_INVOICE, 1, 400);
    add(0, RECON_LINE, 2, -500);
    add(3, RECON_INVOICE, 1, 500);
    add(0, RECON_CASH, 1, -700);
    add(4, RECON_LINE, 3, -1000);
    add(4, RECON_INVOICE, 1, 1000);
    add(0, RECON_LINE, 4, -1000);
}

static void t_the_unbalanced_counters_agree_with_a_full_scan(ctest_t *test) {
    uint32_t ref;
    CHECK(test, rcfx_setup(&g_world));
    build_mixed_matches();
    CHECK_EQ_U64(test, g_world.recon.n_matches, 5);
    CHECK_EQ_U64(test, rcfx_dissolve(&g_world, 3, "Split wrong"), RCFX_ACCEPTED);
    for (ref = 1; ref <= 4; ref++) {
        CHECK_EQ_U64(test, g_world.recon.line_unbalanced[ref - 1u], scanned_unbalanced(RECON_LINE, ref));
    }
    CHECK_EQ_U64(test, g_world.recon.invoice_unbalanced[0], scanned_unbalanced(RECON_INVOICE, 1));
    CHECK_EQ_U64(test, g_world.recon.cash_unbalanced[0], scanned_unbalanced(RECON_CASH, 1));
    CHECK_EQ_U64(test, g_world.recon.invoice_unbalanced[0], 2);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")), 3);
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 2400);
}

CTEST_SUITE("recon_balance",
    {"a_leva_line_is_allocated_by_its_rounded_euro_value", t_a_leva_line_is_allocated_by_its_rounded_euro_value},
    {"a_leva_invoice_paid_from_a_euro_account", t_a_leva_invoice_paid_from_a_euro_account},
    {"halves_rounded_apart_need_a_reason_for_the_cent", t_halves_rounded_apart_need_a_reason_for_the_cent},
    {"a_currency_without_a_euro_rate_is_never_matched", t_a_currency_without_a_euro_rate_is_never_matched},
    {"a_line_split_over_two_matches_is_matched_when_both_balance",
     t_a_line_split_over_two_matches_is_matched_when_both_balance},
    {"a_partial_payment_leaves_the_invoice_open", t_a_partial_payment_leaves_the_invoice_open},
    {"dissolving_restores_allocations_and_counts", t_dissolving_restores_allocations_and_counts},
    {"a_dissolve_needs_who_when_and_why", t_a_dissolve_needs_who_when_and_why},
    {"the_unbalanced_counters_agree_with_a_full_scan", t_the_unbalanced_counters_agree_with_a_full_scan})
