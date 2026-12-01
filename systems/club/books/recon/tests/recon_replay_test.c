#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/recon/tests/rcfx.h"

enum { LOG_CAP = 64 };

static rcfx_world_t g_world;
static recon_slice_t g_replayed;
static recon_slice_t g_doubled;
static ev_t g_log[LOG_CAP];
static size_t g_logged;

static const char k_note[] = "Speaker hire deposit returned after the terrace season ended, minus the cleaning charge";

static void run(uint16_t type, const void *payload, size_t bytes) {
    ev_t out[RCFX_FACTS_CAP];
    if (rcfx_run(&g_world, type, payload, bytes, out) == 1 && g_logged < LOG_CAP) g_log[g_logged++] = out[0];
}

static void add(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount) {
    recon_member_t member = rcfx_member(match, kind, ref, amount);
    run(RECON_ADD_MEMBER, &member, sizeof member);
}

static void put_text(uint32_t match, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t made = rcfx_part(match, field, text, part);
        run(RECON_PUT_TEXT, &made, sizeof made);
    }
}

static void dissolve(uint32_t match, const char *why) {
    recon_dissolve_t decision = rcfx_dissolution(match, why);
    run(RECON_DISSOLVE, &decision, sizeof decision);
    put_text(match, RECON_TEXT_DISSOLVE, why);
}

static bool world(void) {
    g_logged = 0;
    return rcfx_setup(&g_world) && rcfx_line(&g_world, RCFX_MAIN, "2026-10-05", -24580) == 1 &&
           rcfx_line(&g_world, RCFX_LEVA, "2026-10-06", -48075) == 2 &&
           rcfx_line(&g_world, RCFX_MAIN, "2026-11-02", 4000) == 3 &&
           rcfx_invoice(&g_world, INVOICES_KIND_INVOICE, 49160, RCFX_EUR) == 1 &&
           rcfx_cash(&g_world, "2026-10-09", LEDGER_OUT, 3250) == 1;
}

static void matches(void) {
    recon_member_t refund = rcfx_reason(3, RECON_REASON_REFUND, -4000);
    recon_member_t fee = rcfx_reason(2, RECON_REASON_FEE, 3250);
    add(0, RECON_LINE, 1, -24580);
    add(1, RECON_INVOICE, 1, 24580);
    add(1, RECON_INVOICE, 1, 24580);
    add(0, RECON_LINE, 2, -24580);
    add(2, RECON_INVOICE, 1, 24580);
    add(0, RECON_LINE, 3, 4000);
    refund.note_len = (uint8_t)strlen(k_note);
    run(RECON_ADD_MEMBER, &refund, sizeof refund);
    put_text(3, RECON_TEXT_NOTE, k_note);
    put_text(3, RECON_TEXT_NOTE, k_note);
    dissolve(2, "Leva line belongs to another invoice");
    dissolve(2, "Again");
    add(0, RECON_CASH, 1, -3250);
    run(RECON_ADD_MEMBER, &fee, sizeof fee);
    fee.match = 4;
    run(RECON_ADD_MEMBER, &fee, sizeof fee);
}

static bool scenario(void) {
    if (!world()) return false;
    matches();
    if (!rcfx_close_month(&g_world, "2026-10-01")) return false;
    add(0, RECON_LINE, 2, -100);
    return true;
}

static void replay(recon_slice_t *slice, unsigned times) {
    size_t position;
    unsigned time;
    memset(slice, 0, sizeof *slice);
    for (position = 0; position < g_logged; position++) {
        unsigned applied = g_log[position].h.type == RECON_REJECTED ? 1u : times;
        for (time = 0; time < applied; time++) recon_fold(slice, &g_log[position]);
    }
}

static void t_the_scenario_logs_one_fact_per_accepted_or_refused_command(ctest_t *test) {
    CHECK(test, scenario());
    CHECK_EQ_U64(test, g_logged, 17);
    CHECK_EQ_U64(test, g_world.recon.n_matches, 4);
    CHECK_EQ_U64(test, g_world.recon.n_members, 8);
    CHECK_EQ_U64(test, g_world.recon.n_rejected, 5);
    CHECK_EQ_U64(test, g_world.recon.n_refused, 0);
    CHECK_EQ_U64(test, recon_text(&g_world.recon, 3, RECON_TEXT_NOTE).len, strlen(k_note));
    CHECK_EQ_I64(test, recon_invoice_allocated(&g_world.recon, 1), 24580);
    CHECK_EQ_U64(test, recon_month_unbalanced(&g_world.recon, rcfx_day("2026-10-01")), 0);
}

static void t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes(ctest_t *test) {
    CHECK(test, scenario());
    replay(&g_replayed, 1);
    CHECK_EQ_MEM(test, &g_replayed, sizeof g_replayed, &g_world.recon, sizeof g_world.recon);
    replay(&g_replayed, 1);
    CHECK(test, memcmp(&g_replayed, &g_world.recon, sizeof g_replayed) == 0);
}

static void t_every_state_fact_applied_twice_equals_once(ctest_t *test) {
    CHECK(test, scenario());
    replay(&g_replayed, 1);
    replay(&g_doubled, 2);
    CHECK(test, memcmp(&g_doubled, &g_replayed, sizeof g_replayed) == 0);
    CHECK_EQ_U64(test, g_doubled.n_members, 8);
    CHECK_EQ_U64(test, g_doubled.pool_used, strlen(k_note) + strlen("Leva line belongs to another invoice"));
}

static void t_a_fact_the_fold_cannot_place_is_counted(ctest_t *test) {
    recon_member_t skipped = rcfx_member(5, RECON_LINE, 1, -1);
    recon_member_t reason_first = rcfx_reason(1, RECON_REASON_FEE, 1);
    recon_dissolve_t unknown = rcfx_dissolution(9, "x");
    ev_t fact;
    memset(&g_replayed, 0, sizeof g_replayed);
    skipped.night = rcfx_day("2026-10-05");
    fact = rcfx_ev(RECON_MEMBER_ADDED, &skipped, sizeof skipped);
    recon_fold(&g_replayed, &fact);
    fact = rcfx_ev(RECON_MEMBER_ADDED, &reason_first, sizeof reason_first);
    recon_fold(&g_replayed, &fact);
    fact = rcfx_ev(RECON_DISSOLVED, &unknown, sizeof unknown);
    recon_fold(&g_replayed, &fact);
    CHECK_EQ_U64(test, g_replayed.n_rejected, 3);
    CHECK_EQ_U64(test, g_replayed.n_matches, 0);
    CHECK_EQ_U64(test, g_replayed.n_members, 0);
}

CTEST_SUITE("recon_replay",
    {"the_scenario_logs_one_fact_per_accepted_or_refused_command",
     t_the_scenario_logs_one_fact_per_accepted_or_refused_command},
    {"replaying_the_log_into_a_zero_slice_gives_the_same_bytes",
     t_replaying_the_log_into_a_zero_slice_gives_the_same_bytes},
    {"every_state_fact_applied_twice_equals_once", t_every_state_fact_applied_twice_equals_once},
    {"a_fact_the_fold_cannot_place_is_counted", t_a_fact_the_fold_cannot_place_is_counted})
