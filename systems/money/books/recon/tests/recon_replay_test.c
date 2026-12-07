#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/recon/tests/recon_world.h"

static recon_state replayed;
static recon_state doubled;

static const char note_text[] = "Speaker hire deposit returned after the terrace season ended, minus the cleaning charge";
static const char dissolve_text[] = "Leva line belongs to another invoice";

static void add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    books_recon_member_added member = world_member(match, kind, ref, amount);
    (void)world_add(&member);
}

static bool world(void) {
    world_setup();
    world_log_start();
    return world_line(WORLD_MAIN, "2026-10-05", -24580) == 1 && world_line(WORLD_LEVA, "2026-10-06", -48075) == 2 &&
           world_line(WORLD_MAIN, "2026-11-02", 4000) == 3 &&
           world_invoice(INVOICES_KIND_INVOICE, 49160, WORLD_EUR) == 1 &&
           world_cash("2026-10-09", LEDGER_SHARED_OUT, 3250) == 1;
}

static void matches(void) {
    books_recon_member_added refund = world_reason(3, BOOKS_REASON_REFUND, -4000);
    books_recon_member_added fee = world_reason(2, BOOKS_REASON_FEE, 3250);
    add(0, BOOKS_MEMBER_LINE, 1, -24580);
    add(1, BOOKS_MEMBER_INVOICE, 1, 24580);
    add(1, BOOKS_MEMBER_INVOICE, 1, 24580);
    add(0, BOOKS_MEMBER_LINE, 2, -24580);
    add(2, BOOKS_MEMBER_INVOICE, 1, 24580);
    add(0, BOOKS_MEMBER_LINE, 3, 4000);
    refund.text_missing = 1;
    refund.night = recon_world_day("2026-11-02");
    world_fold_member(&refund, NULL);
    world_fold_text(3, BOOKS_RECON_TEXT_NOTE, note_text);
    world_fold_text(3, BOOKS_RECON_TEXT_NOTE, note_text);
    (void)world_dissolve(2, dissolve_text);
    (void)world_dissolve(2, "Again");
    add(0, BOOKS_MEMBER_CASH, 1, -3250);
    (void)world_add(&fee);
    fee.match = 4;
    (void)world_add(&fee);
}

static bool scenario(void) {
    if (!world()) return false;
    matches();
    if (!recon_world_close_month("2026-10-01")) return false;
    add(0, BOOKS_MEMBER_LINE, 2, -100);
    world_log_stop();
    return true;
}

static void fold_entry(recon_state *state, const ev_head *head, const unsigned char *payload) {
    const ev_selector *selector = &recon_module.selectors[0];
    for (uint32_t position = 0; position < selector->fold_count; position++) {
        if (selector->folds[position].kind == head->kind) selector->folds[position].fold(state, head, payload);
    }
}

static void replay(recon_state *state, unsigned times) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(state, 0, sizeof *state);
    for (uint32_t index = 0; world_log_entry(index, &head, &payload); index++) {
        unsigned applied = head.kind == BOOKS_RECON_REJECTED ? 1u : times;
        for (unsigned time = 0; time < applied; time++) fold_entry(state, &head, payload);
    }
}

static void t_the_scenario_logs_one_fact_per_accepted_or_refused_command(ctest_t *test) {
    CHECK(test, scenario());
    CHECK_EQ_U64(test, world_log_count(), 15);
    CHECK_EQ_U64(test, world_book()->n_matches, 4);
    CHECK_EQ_U64(test, world_book()->n_members, 8);
    CHECK_EQ_U64(test, world_book()->n_rejected, 4);
    CHECK_EQ_U64(test, world_book()->n_refused, 0);
    CHECK_EQ_U64(test, recon_text(world_book(), 3, BOOKS_RECON_TEXT_NOTE).len, strlen(note_text));
    CHECK_EQ_I64(test, recon_invoice_allocated(world_book(), 1), 24580);
    CHECK_EQ_U64(test, recon_month_unbalanced(world_book(), recon_world_day("2026-10-01")), 0);
}

static void t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes(ctest_t *test) {
    CHECK(test, scenario());
    replay(&replayed, 1);
    CHECK_EQ_MEM(test, &replayed.matches, sizeof replayed.matches, world_book(), sizeof replayed.matches);
    replay(&replayed, 1);
    CHECK(test, memcmp(&replayed.matches, world_book(), sizeof replayed.matches) == 0);
}

static void t_every_state_fact_applied_twice_equals_once(ctest_t *test) {
    CHECK(test, scenario());
    replay(&replayed, 1);
    replay(&doubled, 2);
    CHECK(test, memcmp(&doubled, &replayed, sizeof replayed) == 0);
    CHECK_EQ_U64(test, doubled.matches.n_members, 8);
    CHECK_EQ_U64(test, doubled.matches.pool_used, strlen(note_text) + strlen(dissolve_text));
}

static void t_a_fact_the_fold_cannot_place_is_counted(ctest_t *test) {
    books_recon_member_added skipped = world_member(5, BOOKS_MEMBER_LINE, 1, -1);
    books_recon_member_added reason_first = world_reason(1, BOOKS_REASON_FEE, 1);
    books_recon_dissolved unknown = world_dissolving(9, "x").dissolved;
    world_setup();
    skipped.night = recon_world_day("2026-10-05");
    world_fold_member(&skipped, NULL);
    world_fold_member(&reason_first, NULL);
    world_fold_dissolved(&unknown, "x");
    CHECK_EQ_U64(test, world_book()->n_rejected, 3);
    CHECK_EQ_U64(test, world_book()->n_matches, 0);
    CHECK_EQ_U64(test, world_book()->n_members, 0);
}

CTEST_SUITE("recon_replay",
    {"the_scenario_logs_one_fact_per_accepted_or_refused_command",
     t_the_scenario_logs_one_fact_per_accepted_or_refused_command},
    {"replaying_the_log_into_a_zero_slice_gives_the_same_bytes",
     t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes},
    {"every_state_fact_applied_twice_equals_once", t_every_state_fact_applied_twice_equals_once},
    {"a_fact_the_fold_cannot_place_is_counted", t_a_fact_the_fold_cannot_place_is_counted})
