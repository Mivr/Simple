#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

static void t_selector_sizes_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(viva_sync_sync), 552);
    CHECK_EQ_U64(test, sizeof(viva_sync_asked), 8);
    CHECK_EQ_U64(test, sizeof(viva_sync_pending), 16);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, arg), 0);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, pass_started_utc), 56);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, left_s), 96);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, failing_age_s), 140);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, fresh), 172);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, asked), 192);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, pending), 224);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, raised), 288);
    CHECK_EQ_U64(test, offsetof(viva_sync_sync, wake_s), 544);
}

static void t_constants_match_the_contract(ctest_t *test) {
    CHECK_EQ_U64(test, VIVA_SYNC_SPACING_S, 2);
    CHECK_EQ_U64(test, VIVA_SYNC_GIVE_UP_S, 60);
    CHECK_EQ_U64(test, VIVA_SYNC_RETRY_BASE_S, 60);
    CHECK_EQ_U64(test, VIVA_SYNC_RETRY_CAP_S, 900);
    CHECK_EQ_U64(test, VIVA_SYNC_LIMITED_BASE_S, 10);
    CHECK_EQ_U64(test, VIVA_SYNC_RETRY_AFTER_MAX_S, OUTCALL_RETRY_AFTER_MAX);
    CHECK_EQ_U64(test, VIVA_SYNC_FAILING_S, 86400);
    CHECK_EQ_U64(test, VIVA_SYNC_TOKEN_MARGIN_S, 120);
    CHECK_EQ_U64(test, VIVA_SYNC_ASKED_CAP, 4);
    CHECK_EQ_U64(test, VIVA_SYNC_BUDGET_MS, OUTCALL_BUDGET_MAX_MS);
    CHECK_EQ_U64(test, VIVA_SYNC_SUBJECT_USED_BYTES + 8u, NOTIFY_SUBJECT_BYTES);
    CHECK_EQ_U64(test, VIVA_SYNC_COUNTS, 11);
    CHECK_EQ_U64(test, VIVA_SYNC_FRESH_AGE, 1u << VIVA_SYNC_COUNTS);
}

static bool handles(uint16_t kind, uint16_t emits) {
    for (uint16_t index = 0; index < viva_sync_module.handler_count; index++) {
        const ev_handler *row = &viva_sync_module.handlers[index];
        if (row->kind == kind) return row->emit_count == emits;
    }
    return false;
}

static bool wakes_only_on(const uint16_t *kinds, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!handles(kinds[index], 1)) return false;
    }
    return true;
}

static void t_the_module_handles_twelve_kinds_and_reads_three_selectors(ctest_t *test) {
    static const uint16_t wake_only[] = {EV_KIND_STARTED, VIVA_PULL_AGAIN, EV_SCOPE_SLOT * EV_SCOPE_KINDS,
                                         OUTSIDE_FOREIGN_NOTIFY_OPENED, OUTSIDE_FOREIGN_NOTIFY_REJECTED,
                                         OUTSIDE_FOREIGN_BANK_CARDPAY_SALE_SET, OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO,
                                         OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED};
    CHECK_EQ_U64(test, viva_sync_module.handler_count, 12);
    CHECK(test, handles(VIVA_CLOCK_TICK, 4) && handles(VIVA_OUTCALL_DONE, 3) && handles(EV_KIND_STEP_REFUSED, 2));
    CHECK(test, wakes_only_on(wake_only, sizeof wake_only / sizeof wake_only[0]));
    CHECK_EQ_U64(test, viva_sync_module.read_count, 3);
    CHECK(test, strcmp(viva_sync_module.reads[0].selector, "viva.sync") == 0);
    CHECK(test, strcmp(viva_sync_module.reads[1].selector, "outside.money") == 0);
    CHECK(test, strcmp(viva_sync_module.reads[2].selector, "outside.venue") == 0);
    CHECK_EQ_U64(test, viva_sync_module.slot_count, 1);
    CHECK(test, viva_sync_module.slots[0] == &sync_run_wanted_entry);
}

static void t_the_fold_owns_the_sync_selector_and_takes_thirteen_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, viva_sync_module.selector_count, 1);
    CHECK(test, strcmp(viva_sync_module.name, "viva.sync") == 0);
    CHECK(test, strcmp(viva_sync_module.selectors[0].name, "viva.sync") == 0);
    CHECK_EQ_U64(test, viva_sync_module.selectors[0].fold_count, 13);
    CHECK_EQ_U64(test, viva_sync_module.state_bytes, sizeof(viva_sync_state));
}

static void t_the_wiring_opens_in_the_bench_with_its_neighbours(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    CHECK(test, viva_sync_bench_sync() != NULL);
    CHECK(test, viva_sync_bench_money() != NULL);
    CHECK(test, viva_sync_bench_venue() != NULL);
    CHECK_EQ_U64(test, viva_sync_bench_sync()->call, 0);
}

CTEST_SUITE("viva_sync_layout",
            {"selector_sizes_and_offsets_are_pinned", t_selector_sizes_and_offsets_are_pinned},
            {"constants_match_the_contract", t_constants_match_the_contract},
            {"the_module_handles_twelve_kinds_and_reads_three_selectors",
             t_the_module_handles_twelve_kinds_and_reads_three_selectors},
            {"the_fold_owns_the_sync_selector_and_takes_thirteen_kinds",
             t_the_fold_owns_the_sync_selector_and_takes_thirteen_kinds},
            {"the_wiring_opens_in_the_bench_with_its_neighbours", t_the_wiring_opens_in_the_bench_with_its_neighbours})
