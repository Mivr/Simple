#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static uint8_t add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    return world_add(&member);
}

static bool balanced(uint32_t match) {
    const recon_match *record = recon_match_of(world_book(), match);
    return record != NULL && (record->flags & RECON_MATCH_BALANCED) != 0 && record->sum_cents == 0;
}

static bool line_matched(uint32_t line) {
    recon_line facts = world_line_facts(line);
    return recon_line_matched(world_book(), &facts);
}

static void t_a_leva_line_is_allocated_by_its_rounded_euro_value(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_LEVA, "2026-10-06", -48075), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 24580, WORLD_EUR), 1);
    CHECK(test, world_line_facts(1).has_euro == 1);
    CHECK_EQ_I64(test, world_line_facts(1).euro_cents, -24580);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -48075), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -24581), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 24580), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), -24580);
}

static void t_a_leva_invoice_paid_from_a_euro_account(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -24580), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 48075, WORLD_BGN), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -24580), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 24581), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 24580), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
}

static void t_halves_rounded_apart_need_a_reason_for_the_cent(ctest_t *test) {
    books_recon_member_added rounding = world_reason(1, BOOKS_REASON_OTHER, 1);
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_LEVA, "2026-10-06", -101), 1);
    CHECK_EQ_U64(test, world_line(WORLD_LEVA, "2026-10-07", -101), 2);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 202, WORLD_BGN), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -52), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_LINE, 2, -52), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 104), BOOKS_RECON_REJECT_OVER);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 103), WORLD_ACCEPTED);
    CHECK(test, !balanced(1) && !line_matched(1) && !line_matched(2));
    CHECK_EQ_I64(test, recon_match_of(world_book(), 1)->sum_cents, -1);
    rounding.note_len = 8;
    CHECK_EQ_U64(test, world_add_note(&rounding, "Rounding"), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1) && line_matched(2));
}

static void t_a_currency_without_a_euro_rate_is_never_matched(ctest_t *test) {
    recon_open open;
    recon_line facts;
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_DOLLAR, "2026-10-06", -5000), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -5000), BOOKS_RECON_REJECT_NOT_USABLE);
    CHECK(test, !line_matched(1));
    facts = world_line_facts(1);
    CHECK(test, recon_open_cash(world_book(), world_reads()->ledger, recon_world_day("2026-10-01"), &open));
    CHECK(test, recon_open_line(world_book(), &facts, &open));
    CHECK_EQ_U64(test, open.lines, 1);
    CHECK_EQ_I64(test, open.lines_cents, 0);
    CHECK_EQ_U64(test, open.first_line, 1);
}

static void t_a_line_split_over_two_matches_is_matched_when_both_balance(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -100000), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 40000, WORLD_EUR), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 60000, WORLD_EUR), 2);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -40000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 40000), WORLD_ACCEPTED);
    CHECK(test, !line_matched(1));
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -60000), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), -100000);
    CHECK_EQ_U64(test, recon_unbalanced_of(world_book(), BOOKS_MEMBER_LINE, 1), 1);
    CHECK(test, !line_matched(1));
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_INVOICE, 2, 60000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_unbalanced_of(world_book(), BOOKS_MEMBER_LINE, 1), 0);
    CHECK(test, line_matched(1));
}

static void t_a_partial_payment_leaves_the_invoice_open(ctest_t *test) {
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -30000), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 50000, WORLD_EUR), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -30000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(1, BOOKS_MEMBER_INVOICE, 1, 30000), WORLD_ACCEPTED);
    CHECK(test, balanced(1) && line_matched(1));
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 30000);
    CHECK(test, recon_invoice_allocated(world_book(), 1) != money_invoices_gross_cents(recon_world_invoices(), 1));
}

static void t_dissolving_restores_allocations_and_counts(ctest_t *test) {
    uint32_t ids[2];
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -30000), 1);
    CHECK_EQ_U64(test, world_invoice(INVOICES_KIND_INVOICE, 30000, WORLD_EUR), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -30000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-17")), 1);
    CHECK_EQ_U64(test, world_dissolve(1, "Wrong invoice"), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 0);
    CHECK_EQ_I64(test, recon_line_allocated(world_book(), 1), 0);
    CHECK_EQ_U64(test, recon_unbalanced_of(world_book(), BOOKS_MEMBER_LINE, 1), 0);
    CHECK_EQ_U64(test, recon_match_of(world_book(), 1)->dissolved_by, WORLD_PERSON);
    CHECK_EQ_U64(test, recon_matches_of(world_book(), (recon_ref){.ref = 1, .kind = BOOKS_MEMBER_LINE}, ids, 2), 0);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -30000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, add(2, BOOKS_MEMBER_INVOICE, 1, 30000), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, world_dissolve(2, "Paid twice"), WORLD_ACCEPTED);
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 0);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 0);
    CHECK_EQ_U64(test, world_dissolve(2, "Again"), BOOKS_RECON_REJECT_DISSOLVED);
    CHECK_EQ_U64(test, world_dissolve(3, "Unknown"), BOOKS_RECON_REJECT_UNKNOWN);
}

static void t_a_dissolve_needs_who_when_and_why(ctest_t *test) {
    recon_dissolving dissolving = world_dissolving(1, "Wrong");
    world_setup();
    CHECK_EQ_U64(test, world_line(WORLD_MAIN, "2026-10-06", -300), 1);
    CHECK_EQ_U64(test, add(0, BOOKS_MEMBER_LINE, 1, -300), WORLD_ACCEPTED);
    dissolving.dissolved.person = 0;
    CHECK_EQ_U64(test, world_dissolve_as(&dissolving), BOOKS_RECON_REJECT_BAD_FIELD);
    dissolving = world_dissolving(1, "");
    CHECK_EQ_U64(test, world_dissolve_as(&dissolving), BOOKS_RECON_REJECT_BAD_FIELD);
    dissolving = world_dissolving(1, "Wrong");
    dissolving.dissolved.reserved[5] = 1;
    CHECK_EQ_U64(test, world_dissolve_as(&dissolving), BOOKS_RECON_REJECT_BAD_FIELD);
    dissolving = world_dissolving(1, "Wrong");
    dissolving.seconds = -1;
    CHECK_EQ_U64(test, world_dissolve_as(&dissolving), BOOKS_RECON_REJECT_BAD_FIELD);
    dissolving = world_dissolving(1, "Bad\tbyte");
    CHECK_EQ_U64(test, world_dissolve_as(&dissolving), BOOKS_RECON_REJECT_BAD_FIELD);
    dissolving = world_dissolving(1, "Wrong");
    dissolving.dissolved.text_missing = 1;
    CHECK_EQ_U64(test, world_dissolve_as(&dissolving), BOOKS_RECON_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, recon_rejected_dissolve(1, BOOKS_RECON_REJECT_BAD_FIELD).match, 1);
    CHECK_EQ_U64(test, recon_rejected_dissolve(1, BOOKS_RECON_REJECT_BAD_FIELD).request, BOOKS_REQUEST_UNMATCH);
    CHECK_EQ_U64(test, world_book()->n_rejected, 6);
}

static uint8_t scanned_unbalanced(uint8_t kind, uint32_t ref) {
    uint32_t count = 0;
    for (uint32_t position = 0; position < world_book()->n_members; position++) {
        const recon_member *member = &world_book()->members[position];
        const recon_match *match = recon_match_of(world_book(), member->match);
        if (member->kind != kind || member->ref != ref) continue;
        if ((match->flags & RECON_MATCH_DISSOLVED) == 0 && match->sum_cents != 0) count++;
    }
    return (uint8_t)count;
}

static void build_mixed_matches(void) {
    for (uint32_t line = 1; line <= 4; line++) {
        if (world_line(WORLD_MAIN, "2026-10-08", -1000) != line) return;
    }
    world_invoice(INVOICES_KIND_INVOICE, 3000, WORLD_EUR);
    world_cash("2026-10-08", LEDGER_SHARED_OUT, 700);
    add(0, BOOKS_MEMBER_LINE, 1, -1000);
    add(1, BOOKS_MEMBER_INVOICE, 1, 1000);
    add(0, BOOKS_MEMBER_LINE, 2, -500);
    add(2, BOOKS_MEMBER_INVOICE, 1, 400);
    add(0, BOOKS_MEMBER_LINE, 2, -500);
    add(3, BOOKS_MEMBER_INVOICE, 1, 500);
    add(0, BOOKS_MEMBER_CASH, 1, -700);
    add(4, BOOKS_MEMBER_LINE, 3, -1000);
    add(4, BOOKS_MEMBER_INVOICE, 1, 1000);
    add(0, BOOKS_MEMBER_LINE, 4, -1000);
}

static void t_the_unbalanced_counters_agree_with_a_full_scan(ctest_t *test) {
    world_setup();
    build_mixed_matches();
    CHECK_EQ_U64(test, world_book()->n_matches, 5);
    CHECK_EQ_U64(test, world_dissolve(3, "Split wrong"), WORLD_ACCEPTED);
    for (uint32_t ref = 1; ref <= 4; ref++) {
        CHECK_EQ_U64(test, recon_unbalanced_of(world_book(), BOOKS_MEMBER_LINE, ref),
                     scanned_unbalanced(BOOKS_MEMBER_LINE, ref));
    }
    CHECK_EQ_U64(test, world_book()->invoice_unbalanced[0], scanned_unbalanced(BOOKS_MEMBER_INVOICE, 1));
    CHECK_EQ_U64(test, world_book()->cash_unbalanced[0], scanned_unbalanced(BOOKS_MEMBER_CASH, 1));
    CHECK_EQ_U64(test, world_book()->invoice_unbalanced[0], 2);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 3);
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 2400);
}

static void t_matches_of_lists_the_live_holders_in_order(ctest_t *test) {
    uint32_t ids[3] = {0, 0, 0};
    recon_ref invoice = {.ref = 1, .kind = BOOKS_MEMBER_INVOICE};
    world_setup();
    build_mixed_matches();
    CHECK_EQ_U64(test, recon_matches_of(world_book(), invoice, ids, 3), 3);
    CHECK(test, ids[0] == 1 && ids[1] == 2 && ids[2] == 3);
    CHECK_EQ_U64(test, recon_matches_of(world_book(), invoice, ids, 2), 2);
    CHECK(test, ids[0] == 1 && ids[1] == 2);
    CHECK_EQ_U64(test, world_dissolve(2, "Split wrong"), WORLD_ACCEPTED);
    CHECK_EQ_U64(test, recon_matches_of(world_book(), invoice, ids, 3), 3);
    CHECK(test, ids[0] == 1 && ids[1] == 3 && ids[2] == 4);
    invoice.kind = BOOKS_MEMBER_REASON;
    CHECK_EQ_U64(test, recon_matches_of(world_book(), invoice, ids, 3), 0);
    invoice = (recon_ref){.ref = RECON_INVOICES_CAP + 1u, .kind = BOOKS_MEMBER_INVOICE};
    CHECK_EQ_U64(test, recon_matches_of(world_book(), invoice, ids, 3), 0);
    CHECK_EQ_U64(test, recon_matches_of(world_book(), invoice, ids, 0), 0);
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
    {"the_unbalanced_counters_agree_with_a_full_scan", t_the_unbalanced_counters_agree_with_a_full_scan},
    {"matches_of_lists_the_live_holders_in_order", t_matches_of_lists_the_live_holders_in_order})
