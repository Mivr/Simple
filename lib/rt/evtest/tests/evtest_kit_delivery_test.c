#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"
#include "lib/rt/evtest/tests/rest.h"

enum { GO_ENTRY_BYTES = 48, HOP_ENTRY_BYTES = 48, ROOMY_JOURNAL = 96, PARTS = CHAIN_LEFT | CHAIN_BOOK };

static evtest_kit kit;
static chain_book_state saved_book;
static uint32_t saved_used;
static _Alignas(8) unsigned char saved_journal[CHAIN_JOURNAL_BYTES];
static _Alignas(8) unsigned char small_journal[ROOMY_JOURNAL];

static evtest_event go_event(chain_go *order, uint16_t act, uint16_t arg) {
    *order = (chain_go){.act = act, .arg = arg, .reserved = 0};
    return chain_event(CHAIN_GO, order, sizeof *order);
}

static bool open_small(uint32_t bytes) {
    evtest_config config = chain_config("chain.left", PARTS);
    evtest_kit_config extra = chain_extra();
    extra.journal = bytes == 0 ? NULL : small_journal;
    extra.journal_bytes = bytes;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void save_kit(void) {
    saved_used = kit.journal_used;
    memcpy(saved_journal, kit.extra.journal, saved_used);
    memcpy(&saved_book, &chain_books[0], sizeof saved_book);
}

static void check_same_as_saved(ctest_t *test) {
    CHECK_EQ_MEM(test, kit.extra.journal, kit.journal_used, saved_journal, saved_used);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof saved_book, &saved_book, sizeof saved_book);
}

static void t_a_delivery_folded_whole_equals_a_step_of_the_same_event(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 2);
    for (uint32_t stored = 0; stored < 2; stored++) {
        event.stored = stored == 1;
        CHECK(test, chain_open(&kit, "chain.left", PARTS));
        CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
        CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
        save_kit();
        CHECK(test, chain_open(&kit, "chain.left", PARTS));
        CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
        check_same_as_saved(test);
        CHECK_EQ_U64(test, kit.journal_used, GO_ENTRY_BYTES + HOP_ENTRY_BYTES);
        CHECK_EQ_U64(test, kit.extra.journal[16], stored);
    }
}

static void t_fold_delivery_folds_the_input_before_its_outputs(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 3);
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP2, 1, 2), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count == 3);
    if (log == NULL) return;
    CHECK_EQ_U64(test, log->lines[1].kind, CHAIN_GO);
    CHECK_EQ_U64(test, log->lines[1].seq, 2);
    CHECK_EQ_U64(test, log->lines[1].cause, 0);
    CHECK_EQ_U64(test, log->lines[2].kind, CHAIN_HOP1);
    CHECK_EQ_U64(test, log->lines[2].seq, 3);
    CHECK_EQ_U64(test, log->lines[2].cause, 2);
    CHECK(test, chain_twin_open(PARTS));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_fold_delivery_refuses_a_wrong_input_given_back(ctest_t *test) {
    chain_go order;
    chain_go other;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 2);
    evtest_event wrong = go_event(&other, CHAIN_ACT_HOP, 3);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &wrong), EVTEST_ARG);
    wrong = event;
    wrong.kind = CHAIN_PING;
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &wrong), EVTEST_ARG);
    wrong = event;
    wrong.len = sizeof order - 4u;
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &wrong), EVTEST_ARG);
    wrong.payload = NULL;
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &wrong), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, NULL), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, 0);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, 2);
}

static void t_a_second_fold_of_the_delivery_is_an_argument_error(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 1);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    save_kit();
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    check_same_as_saved(test);
}

static void t_fold_delivery_after_fold_outputs_is_an_argument_error(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 1);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    save_kit();
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    check_same_as_saved(test);
}

static void t_fold_delivery_after_a_refused_delivery_is_an_argument_error(ctest_t *test) {
    chain_go order;
    evtest_event good = go_event(&order, CHAIN_ACT_HOP, 1);
    chain_go bad_order;
    evtest_event bad = go_event(&bad_order, CHAIN_ACT_TOO_MANY, 0);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &good), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &bad), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &bad), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &good), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static void t_fold_delivery_without_room_folds_nothing(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 1);
    CHECK(test, open_small(GO_ENTRY_BYTES + HOP_ENTRY_BYTES - 8u));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_MEMORY);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, 0);
    CHECK(test, open_small(0));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_MEMORY);
    CHECK(test, open_small(GO_ENTRY_BYTES + HOP_ENTRY_BYTES));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, GO_ENTRY_BYTES + HOP_ENTRY_BYTES);
}

static void t_fold_delivery_needs_the_last_numbered_call_to_be_a_delivery(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 1);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP3, 1, 3), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, CHAIN_TIME), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
}

static void t_a_delivery_that_fails_its_checks_keeps_the_last_delivery(ctest_t *test) {
    chain_go order;
    chain_go high;
    evtest_event event = go_event(&order, CHAIN_ACT_HOP, 2);
    evtest_event invalid = go_event(&high, CHAIN_ACT_HIGH + 1u, 0);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &invalid), EVTEST_INVALID);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, GO_ENTRY_BYTES + HOP_ENTRY_BYTES);
}

static void t_fold_delivery_of_a_delivery_without_outputs_folds_its_input(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_QUIET, 0);
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, GO_ENTRY_BYTES);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, 1);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
}

static void t_fold_delivery_on_a_spoiled_kit_is_an_argument_error(ctest_t *test) {
    chain_go order;
    evtest_event event = go_event(&order, CHAIN_ACT_WRITE_STATE, 0);
    CHECK(test, open_small(0));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_REFUSED);
    CHECK(test, evtest_kit_spoiled(&kit));
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(NULL, &event), EVTEST_ARG);
}

static void t_outputs_caused_by_holds_after_a_delivery_with_three_outputs(ctest_t *test) {
    rest_knock knock = {.count = 3, .reserved = 0};
    evtest_event event = rest_event(REST_KNOCK, &knock, sizeof knock, 7000);
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 3);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 1, 7000));
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 2, 7000));
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 0, 7000));
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 1, 7001));
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 1, INT64_MIN));
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 1, 7000));
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 3);
}

static void t_outputs_caused_by_is_false_without_outputs_and_after_a_cascade(ctest_t *test) {
    rest_knock knock = {.count = 0, .reserved = 0};
    evtest_event event = rest_event(REST_KNOCK, &knock, sizeof knock, 7000);
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 1, 7000));
    CHECK(test, !evtest_outputs_caused_by(NULL, 1, 7000));
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 6);
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 1, CHAIN_TIME));
    CHECK(test, chain_open(&kit, "chain.left", PARTS));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 1, CHAIN_TIME));
}

CTEST_SUITE("kit_delivery",
            {"a_delivery_folded_whole_equals_a_step_of_the_same_event",
             t_a_delivery_folded_whole_equals_a_step_of_the_same_event},
            {"fold_delivery_folds_the_input_before_its_outputs", t_fold_delivery_folds_the_input_before_its_outputs},
            {"fold_delivery_refuses_a_wrong_input_given_back", t_fold_delivery_refuses_a_wrong_input_given_back},
            {"a_second_fold_of_the_delivery_is_an_argument_error",
             t_a_second_fold_of_the_delivery_is_an_argument_error},
            {"fold_delivery_after_fold_outputs_is_an_argument_error",
             t_fold_delivery_after_fold_outputs_is_an_argument_error},
            {"fold_delivery_after_a_refused_delivery_is_an_argument_error",
             t_fold_delivery_after_a_refused_delivery_is_an_argument_error},
            {"fold_delivery_without_room_folds_nothing", t_fold_delivery_without_room_folds_nothing},
            {"fold_delivery_needs_the_last_numbered_call_to_be_a_delivery",
             t_fold_delivery_needs_the_last_numbered_call_to_be_a_delivery},
            {"a_delivery_that_fails_its_checks_keeps_the_last_delivery",
             t_a_delivery_that_fails_its_checks_keeps_the_last_delivery},
            {"fold_delivery_of_a_delivery_without_outputs_folds_its_input",
             t_fold_delivery_of_a_delivery_without_outputs_folds_its_input},
            {"fold_delivery_on_a_spoiled_kit_is_an_argument_error", t_fold_delivery_on_a_spoiled_kit_is_an_argument_error},
            {"outputs_caused_by_holds_after_a_delivery_with_three_outputs",
             t_outputs_caused_by_holds_after_a_delivery_with_three_outputs},
            {"outputs_caused_by_is_false_without_outputs_and_after_a_cascade",
             t_outputs_caused_by_is_false_without_outputs_and_after_a_cascade})
