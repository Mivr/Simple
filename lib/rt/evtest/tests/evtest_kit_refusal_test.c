#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

static evtest_kit kit;
static chain_book_state before;

static bool open_without_journal(const char *module) {
    evtest_config config = chain_config(module, CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    extra.journal = NULL;
    extra.journal_bytes = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void check_refusal(ctest_t *test, ev_refusal reason, uint16_t emit_kind, uint64_t at_seq) {
    evtest_refusal_info refusal = evtest_kit_refusal(&kit);
    CHECK_EQ_I64(test, refusal.reason, reason);
    CHECK_EQ_U64(test, refusal.instance, CHAIN_INSTANCE_LEFT);
    CHECK(test, refusal.module != NULL);
    if (refusal.module != NULL) CHECK_EQ_STR(test, refusal.module, "chain.left");
    CHECK_EQ_U64(test, refusal.kind, CHAIN_GO);
    CHECK_EQ_U64(test, refusal.emit_kind, emit_kind);
    CHECK_EQ_U64(test, refusal.at_seq, at_seq);
    CHECK_EQ_I64(test, evtest_refusal(&kit.bench), reason);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
}

static void t_an_undeclared_emit_names_instance_module_kinds_and_seq(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    check_refusal(test, EV_REFUSED_UNDECLARED_EMIT, CHAIN_HOP2, 2);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 3);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_most_exceeded_names_the_kind_emitted_once_too_often(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_TOO_MANY, 0), EVTEST_REFUSED);
    check_refusal(test, EV_REFUSED_TOO_MANY_EMITS, CHAIN_HOP1, 1);
}

static void t_a_byte_past_the_reservation_names_no_kind(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_STRAY, 0), EVTEST_REFUSED);
    check_refusal(test, EV_REFUSED_INVALID_EMIT, EV_NO_KIND, 1);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_STRAY, CHAIN_STRAY_REACH - 1), EVTEST_REFUSED);
    check_refusal(test, EV_REFUSED_INVALID_EMIT, EV_NO_KIND, 2);
}

static void t_a_refusal_of_another_instance_names_it(ctest_t *test) {
    chain_hop hop = {.from = CHAIN_TRAP_FROM, .depth = 2};
    evtest_event event = chain_event(CHAIN_HOP2, &hop, sizeof hop);
    evtest_refusal_info refusal;
    CHECK(test, chain_open(&kit, "chain.relay", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_REFUSED);
    refusal = evtest_kit_refusal(&kit);
    CHECK_EQ_I64(test, refusal.reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_U64(test, refusal.instance, CHAIN_INSTANCE_RELAY);
    CHECK(test, refusal.module != NULL);
    if (refusal.module != NULL) CHECK_EQ_STR(test, refusal.module, "chain.relay");
    CHECK_EQ_U64(test, refusal.kind, CHAIN_HOP2);
    CHECK_EQ_U64(test, refusal.emit_kind, CHAIN_GO);
}

static void t_an_illegal_state_write_is_refused_and_undone_by_the_refold(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP3, 2, 3), EVTEST_OK);
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_WRITE_STATE, 4), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_U64(test, evtest_kit_refusal(&kit).emit_kind, EV_NO_KIND);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
    CHECK(test, !evtest_kit_spoiled(&kit));
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_without_a_journal_an_illegal_write_spoils_the_kit(ctest_t *test) {
    chain_tally tally = {.folds = 1};
    CHECK(test, open_without_journal("chain.left"));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_WRITE_STATE, 0), EVTEST_REFUSED);
    CHECK(test, evtest_kit_spoiled(&kit));
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 1);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "chain.tally", &tally, sizeof tally), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
    CHECK(test, evtest_kit_spoiled(&kit));
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 2);
}

static void t_without_a_journal_any_refusal_spoils_the_kit(ctest_t *test) {
    CHECK(test, open_without_journal("chain.left"));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK(test, !evtest_kit_spoiled(&kit));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK(test, evtest_kit_spoiled(&kit));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_ARG);
}

static void t_a_refusal_with_a_damaged_journal_spoils_the_kit(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 2), EVTEST_OK);
    kit.extra.journal[20] = 1;
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK(test, evtest_kit_spoiled(&kit));
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_ARG);
}

static void deliver_and_fold(ctest_t *test, uint16_t kind, uint16_t arg) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = arg, .reserved = 0};
    evtest_event event = chain_event(kind, &order, sizeof order);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
}

static void t_a_refused_delivery_then_more_keep_state_the_fold_of_the_journal(ctest_t *test) {
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_WRITE_STATE, 9), EVTEST_REFUSED);
    deliver_and_fold(test, CHAIN_GO, 2);
    deliver_and_fold(test, CHAIN_PING, 3);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_TOO_MANY, 0), EVTEST_REFUSED);
    deliver_and_fold(test, CHAIN_GO, 1);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count == 4);
    if (log != NULL) CHECK_EQ_U64(test, log->lines[1].seq, 4);
    if (log != NULL) CHECK_EQ_U64(test, log->lines[2].seq, 6);
    if (log != NULL) CHECK_EQ_U64(test, log->lines[3].seq, 9);
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_the_next_call_clears_the_refusal(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_NONE);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_NONE);
    CHECK_EQ_U64(test, evtest_kit_refusal(&kit).instance, EV_NO_INSTANCE);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HIGH + 1, 0), EVTEST_INVALID);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_NONE);
}

static void t_kit_deliver_passes_the_bench_results_through(ctest_t *test) {
    chain_hop hop = {.from = 1, .depth = 1};
    evtest_event event = chain_event(CHAIN_HOP1, &hop, sizeof hop);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_NOT_HANDLED);
    event.kind = CHAIN_SEEN + 1;
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HIGH + 1, 0), EVTEST_INVALID);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, NULL), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_deliver(NULL, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 2), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 0);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static void t_a_stored_delivery_skips_the_value_check_only(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HIGH + 1, .arg = 0, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    event.stored = true;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    order.reserved = 1;
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_INVALID);
}

static void t_an_area_below_the_step_budget_is_memory(ctest_t *test) {
    evtest_config config = chain_config("chain.left", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    extra.step_bytes = CHAIN_AREA_BYTES + 8;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_MEMORY);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_MEMORY);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
    extra.step_bytes = CHAIN_AREA_BYTES;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
}

CTEST_SUITE("kit_refusal",
            {"an_undeclared_emit_names_instance_module_kinds_and_seq",
             t_an_undeclared_emit_names_instance_module_kinds_and_seq},
            {"most_exceeded_names_the_kind_emitted_once_too_often",
             t_most_exceeded_names_the_kind_emitted_once_too_often},
            {"a_byte_past_the_reservation_names_no_kind", t_a_byte_past_the_reservation_names_no_kind},
            {"a_refusal_of_another_instance_names_it", t_a_refusal_of_another_instance_names_it},
            {"an_illegal_state_write_is_refused_and_undone_by_the_refold",
             t_an_illegal_state_write_is_refused_and_undone_by_the_refold},
            {"without_a_journal_an_illegal_write_spoils_the_kit", t_without_a_journal_an_illegal_write_spoils_the_kit},
            {"without_a_journal_any_refusal_spoils_the_kit", t_without_a_journal_any_refusal_spoils_the_kit},
            {"a_refusal_with_a_damaged_journal_spoils_the_kit", t_a_refusal_with_a_damaged_journal_spoils_the_kit},
            {"a_refused_delivery_then_more_keep_state_the_fold_of_the_journal",
             t_a_refused_delivery_then_more_keep_state_the_fold_of_the_journal},
            {"the_next_call_clears_the_refusal", t_the_next_call_clears_the_refusal},
            {"kit_deliver_passes_the_bench_results_through", t_kit_deliver_passes_the_bench_results_through},
            {"a_stored_delivery_skips_the_value_check_only", t_a_stored_delivery_skips_the_value_check_only},
            {"an_area_below_the_step_budget_is_memory", t_an_area_below_the_step_budget_is_memory})
