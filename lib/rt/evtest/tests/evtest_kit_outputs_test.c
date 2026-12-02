#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

enum { HOP_ENTRY_BYTES = 48, SOLO = CHAIN_LEFT | CHAIN_BOOK };

static evtest_kit kit;
static evtest hand;
static chain_book_state before;
static _Alignas(8) unsigned char hand_area[CHAIN_AREA_BYTES];
static _Alignas(8) unsigned char small_journal[128];

static evtest_rc deliver_ping(evtest_kit *target, uint16_t arg) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = arg, .reserved = 0};
    evtest_event event = chain_event(CHAIN_PING, &order, sizeof order);
    return evtest_kit_deliver(target, &event);
}

static bool open_hand(void) {
    evtest_config config = chain_config("chain.left", SOLO);
    config.subsystem = chain_subsystem(SOLO, 1);
    config.area = hand_area;
    return evtest_open(&hand, &config, NULL) == EVTEST_OK;
}

static evtest_rc deliver_by_hand(uint16_t arg) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = arg, .reserved = 0};
    evtest_event event = chain_event(CHAIN_PING, &order, sizeof order);
    return evtest_deliver(&hand, &event);
}

static bool fold_by_hand(void) {
    for (uint32_t index = 0; index < evtest_output_count(&hand); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        evtest_event event;
        if (!evtest_output(&hand, index, &head, &payload)) return false;
        event = (evtest_event){.kind = head.kind, .len = head.len, .payload = payload, .time_us = head.time_us};
        if (evtest_fold(&hand, &event) != EVTEST_OK) return false;
    }
    return true;
}

static void t_fold_outputs_equals_the_host_fold_of_the_same_step(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 2, .reserved = 0};
    evtest_event event = chain_event(CHAIN_PING, &order, sizeof order);
    evstep_result result;
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK(test, chain_twin_open(SOLO));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_I64(test, chain_twin_step(&event, 1, &result), EVSTEP_DONE);
    CHECK_EQ_U64(test, result.records, 2);
    CHECK(test, chain_twin_same(&kit.bench));
    CHECK_EQ_U64(test, chain_books[0].tally.folds, 1);
}

static void t_fold_outputs_keeps_the_numbers_the_delivery_gave(ctest_t *test) {
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP3, 1, 3), EVTEST_OK);
    CHECK_EQ_I64(test, deliver_ping(&kit, 2), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count == 2);
    if (log == NULL) return;
    CHECK_EQ_U64(test, log->lines[1].seq, 3);
    CHECK_EQ_U64(test, log->lines[1].cause, 2);
    CHECK_EQ_U64(test, log->lines[1].from, 2);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 4);
}

static void t_fold_outputs_matches_hand_folding_where_state_holds_no_numbers(ctest_t *test) {
    static chain_tally kept;
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, deliver_ping(&kit, 3), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    memcpy(&kept, &chain_books[0].tally, sizeof kept);
    CHECK(test, open_hand());
    CHECK_EQ_I64(test, deliver_by_hand(3), EVTEST_OK);
    CHECK(test, fold_by_hand());
    CHECK_EQ_MEM(test, &chain_books[1].tally, sizeof kept, &kept, sizeof kept);
    CHECK_EQ_U64(test, chain_books[0].log.lines[0].seq, 2);
    CHECK_EQ_U64(test, chain_books[1].log.lines[0].seq, 3);
    CHECK_EQ_U64(test, chain_books[1].log.lines[0].cause, 0);
}

static void t_fold_outputs_twice_folds_once(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, deliver_ping(&kit, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
    CHECK_EQ_U64(test, kit.journal_used, HOP_ENTRY_BYTES);
}

static void t_fold_outputs_after_a_later_fold_still_folds_them(ctest_t *test) {
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, deliver_ping(&kit, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP2, 2, 2), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count == 2);
    if (log != NULL) CHECK_EQ_U64(test, log->lines[0].seq, 3);
    if (log != NULL) CHECK_EQ_U64(test, log->lines[1].seq, 2);
    CHECK(test, chain_twin_open(SOLO));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_fold_outputs_after_a_refused_delivery_is_an_argument_error(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_UNDECLARED, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 1, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_ARG);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
}

static void t_fold_outputs_with_no_outputs_does_nothing(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static bool open_small(uint32_t bytes) {
    evtest_config config = chain_config("chain.left", SOLO);
    evtest_kit_config extra = chain_extra();
    extra.journal = small_journal;
    extra.journal_bytes = bytes;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void t_fold_outputs_needs_journal_room_for_every_output(ctest_t *test) {
    CHECK(test, open_small(HOP_ENTRY_BYTES - 1));
    CHECK_EQ_I64(test, deliver_ping(&kit, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_MEMORY);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 0);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK(test, open_small(HOP_ENTRY_BYTES));
    CHECK_EQ_I64(test, deliver_ping(&kit, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
    CHECK_EQ_U64(test, kit.journal_used, HOP_ENTRY_BYTES);
}

static void t_fold_outputs_of_a_bench_delivery_folds_them(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 1, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    CHECK(test, chain_open(&kit, "chain.left", SOLO));
    CHECK_EQ_I64(test, evtest_deliver(&kit.bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
}

CTEST_SUITE("kit_outputs",
            {"fold_outputs_equals_the_host_fold_of_the_same_step", t_fold_outputs_equals_the_host_fold_of_the_same_step},
            {"fold_outputs_keeps_the_numbers_the_delivery_gave", t_fold_outputs_keeps_the_numbers_the_delivery_gave},
            {"fold_outputs_matches_hand_folding_where_state_holds_no_numbers",
             t_fold_outputs_matches_hand_folding_where_state_holds_no_numbers},
            {"fold_outputs_twice_folds_once", t_fold_outputs_twice_folds_once},
            {"fold_outputs_after_a_later_fold_still_folds_them", t_fold_outputs_after_a_later_fold_still_folds_them},
            {"fold_outputs_after_a_refused_delivery_is_an_argument_error",
             t_fold_outputs_after_a_refused_delivery_is_an_argument_error},
            {"fold_outputs_with_no_outputs_does_nothing", t_fold_outputs_with_no_outputs_does_nothing},
            {"fold_outputs_needs_journal_room_for_every_output", t_fold_outputs_needs_journal_room_for_every_output},
            {"fold_outputs_of_a_bench_delivery_folds_them", t_fold_outputs_of_a_bench_delivery_folds_them})
