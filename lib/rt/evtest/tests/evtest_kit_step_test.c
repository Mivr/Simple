#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"

enum { STEP_OUTPUTS = 6, HOP_ENTRY_BYTES = 48, GO_ENTRY_BYTES = 48 };

typedef struct hop_expect {
    uint16_t kind;
    uint32_t from;
    uint32_t depth;
    uint64_t seq;
    uint64_t cause;
} hop_expect;

static evtest_kit kit;
static chain_book_state before;
static _Alignas(8) unsigned char exact_journal[CHAIN_STEP_BYTES];

static const hop_expect breadth_first[STEP_OUTPUTS] = {
    {CHAIN_HOP1, 1, 1, 2, 1}, {CHAIN_HOP1, 2, 1, 3, 1}, {CHAIN_HOP2, 1, 2, 4, 2},
    {CHAIN_HOP2, 2, 2, 5, 3}, {CHAIN_HOP3, 1, 3, 6, 4}, {CHAIN_HOP3, 2, 3, 7, 5},
};

static void check_output(ctest_t *test, uint32_t index, const hop_expect *expected) {
    chain_hop hop = {.from = expected->from, .depth = expected->depth};
    evtest_expect expect = {.kind = expected->kind, .len = sizeof hop, .payload = &hop};
    ev_head head;
    CHECK(test, evtest_output_is(&kit.bench, index, &expect));
    CHECK(test, evtest_output(&kit.bench, index, &head, NULL));
    CHECK_EQ_U64(test, head.seq, expected->seq);
    CHECK_EQ_U64(test, head.cause, expected->cause);
    CHECK_EQ_I64(test, head.time_us, CHAIN_TIME);
}

static void t_a_step_reaches_both_handlers_and_the_cascade_breadth_first(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), STEP_OUTPUTS);
    for (uint32_t index = 0; index < STEP_OUTPUTS; index++) check_output(test, index, &breadth_first[index]);
    CHECK(test, !evtest_output(&kit.bench, STEP_OUTPUTS, NULL, NULL));
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 8);
    CHECK_EQ_I64(test, evtest_refusal(&kit.bench), EV_REFUSED_NONE);
}

static void t_a_step_folds_every_record_in_the_order_reached(ctest_t *test) {
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count == STEP_OUTPUTS + 1);
    if (log == NULL) return;
    CHECK_EQ_U64(test, log->lines[0].kind, CHAIN_GO);
    CHECK_EQ_U64(test, log->lines[0].seq, 1);
    for (uint32_t index = 0; index < STEP_OUTPUTS; index++) {
        CHECK_EQ_U64(test, log->lines[index + 1].kind, breadth_first[index].kind);
        CHECK_EQ_U64(test, log->lines[index + 1].seq, breadth_first[index].seq);
        CHECK_EQ_U64(test, log->lines[index + 1].cause, breadth_first[index].cause);
    }
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, STEP_OUTPUTS);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 12);
}

static void t_a_step_journals_the_input_and_every_output(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, GO_ENTRY_BYTES + STEP_OUTPUTS * HOP_ENTRY_BYTES);
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
}

static void t_a_step_gives_the_same_records_as_a_host_step(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 2, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    evstep_result result;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, chain_twin_step(&event, 1, &result), EVSTEP_DONE);
    CHECK_EQ_U64(test, result.records, STEP_OUTPUTS + 1);
    CHECK_EQ_U64(test, kit.bench.output_bytes, result.bytes - (EV_RECORD_EVENT_OVERHEAD + sizeof order));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_step_outputs_lie_at_the_start_of_the_area(ctest_t *test) {
    const unsigned char *payload = NULL;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK(test, evtest_output(&kit.bench, 0, NULL, &payload));
    CHECK(test, payload == kit.bench.config.area + EV_RECORD_EVENT_OVERHEAD);
    CHECK_EQ_U64(test, kit.bench.output_bytes, STEP_OUTPUTS * (EV_RECORD_EVENT_OVERHEAD + sizeof(chain_hop)));
    for (uint32_t index = kit.bench.output_bytes; index < kit.bench.config.area_bytes; index++) {
        if (kit.bench.config.area[index] != 0) CHECK(test, false);
    }
}

static void t_a_step_on_a_kind_not_among_the_inputs_is_not_handled(ctest_t *test) {
    chain_hop hop = {.from = 1, .depth = 1};
    evtest_event event = chain_event(CHAIN_HOP1, &hop, sizeof hop);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_NOT_HANDLED);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 8);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), STEP_OUTPUTS);
    CHECK_EQ_U64(test, kit.journal_used, GO_ENTRY_BYTES + STEP_OUTPUTS * HOP_ENTRY_BYTES);
}

static void t_a_step_checks_the_event_as_a_delivery_does(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HIGH + 1, .arg = 0, .reserved = 0};
    evtest_event event = chain_event(CHAIN_GO, &order, sizeof order);
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_INVALID);
    event.kind = CHAIN_SEEN + 1;
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_UNKNOWN_KIND);
    event.kind = CHAIN_GO;
    event.stored = true;
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_U64(test, kit.extra.journal[16], 1);
    order.reserved = 1;
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_INVALID);
}

static void t_a_refused_step_names_where_it_was_refused(ctest_t *test) {
    evtest_refusal_info refusal;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, CHAIN_TRAP_FROM), EVTEST_REFUSED);
    refusal = evtest_kit_refusal(&kit);
    CHECK_EQ_I64(test, refusal.reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_U64(test, refusal.instance, CHAIN_INSTANCE_RELAY);
    CHECK(test, refusal.module != NULL && strcmp(refusal.module, "chain.relay") == 0);
    CHECK_EQ_U64(test, refusal.kind, CHAIN_HOP2);
    CHECK_EQ_U64(test, refusal.emit_kind, CHAIN_GO);
    CHECK_EQ_U64(test, refusal.at_seq, 5);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 4);
}

static void t_a_refused_step_is_refolded_and_keeps_its_input_and_refusal(ctest_t *test) {
    const chain_log *log;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP1, 2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, CHAIN_TRAP_FROM), EVTEST_REFUSED);
    log = chain_log_of(&kit.bench);
    CHECK(test, log != NULL && log->count == 2);
    if (log == NULL) return;
    CHECK_EQ_U64(test, log->lines[1].kind, CHAIN_GO);
    CHECK_EQ_U64(test, log->lines[1].seq, 2);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->refusals, 1);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->last_cause, 2);
    CHECK_EQ_U64(test, kit.journal_used, 48 + 48 + 40 + sizeof(ev_step_refused));
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_a_refused_step_leaves_its_refusal_record_as_the_output(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    ev_step_refused refused;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_TOO_MANY, 0), EVTEST_REFUSED);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, evtest_output(&kit.bench, 0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_U64(test, head.seq, 2);
    CHECK_EQ_U64(test, head.cause, 1);
    if (payload == NULL) return;
    memcpy(&refused, payload, sizeof refused);
    CHECK_EQ_U64(test, refused.reason, EV_REFUSED_TOO_MANY_EMITS);
    CHECK_EQ_U64(test, refused.module, CHAIN_INSTANCE_LEFT);
    CHECK_EQ_I64(test, evtest_refusal(&kit.bench), EV_REFUSED_TOO_MANY_EMITS);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_ARG);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->refusals, 1);
}

static void t_a_step_that_writes_state_is_refused_and_undone(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_fold_hop(&kit, CHAIN_HOP3, 1, 3), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_WRITE_STATE, 1), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->weight, 3);
    CHECK(test, chain_twin_open(CHAIN_ALL));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_fold_outputs_after_a_step_does_nothing(ctest_t *test) {
    uint32_t used;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    used = kit.journal_used;
    memcpy(&before, &chain_books[0], sizeof before);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, kit.journal_used, used);
    CHECK_EQ_MEM(test, &chain_books[0], sizeof before, &before, sizeof before);
}

static void t_a_step_needs_journal_room_for_a_whole_step(ctest_t *test) {
    evtest_config config = chain_config("chain.left", CHAIN_ALL);
    evtest_kit_config extra = chain_extra();
    extra.journal = exact_journal;
    extra.journal_bytes = CHAIN_STEP_BYTES - 8;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_MEMORY);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
    CHECK_EQ_U64(test, chain_log_of(&kit.bench)->count, 0);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    extra.journal_bytes = CHAIN_STEP_BYTES;
    CHECK_EQ_I64(test, evtest_kit_open(&kit, &config, &extra, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_MEMORY);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 8);
}

static void t_a_step_payload_inside_the_area_is_an_argument_error(ctest_t *test) {
    evtest_event event;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    event = chain_event(CHAIN_PING, kit.bench.config.area + kit.bench.output_bytes, sizeof(chain_go));
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_ARG);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), STEP_OUTPUTS);
}

static void t_kit_step_arguments(ctest_t *test) {
    static evtest_kit closed;
    evtest_event event = chain_event(CHAIN_GO, NULL, sizeof(chain_go));
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, evtest_kit_step(NULL, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_step(&kit, NULL), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_step(&kit, &event), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_step(&closed, &event), EVTEST_ARG);
    kit.bench.next_seq = UINT64_MAX - EV_MAX_STEP_BYTES + 1;
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, 0);
}

static void t_a_step_replaces_the_outputs_of_a_delivery(ctest_t *test) {
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL));
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK_EQ_I64(test, chain_step_go(&kit, CHAIN_ACT_QUIET, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_U64(test, kit.bench.output_bytes, 0);
    CHECK_EQ_I64(test, chain_deliver_go(&kit, CHAIN_ACT_HOP, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
}

CTEST_SUITE("kit_step",
            {"a_step_reaches_both_handlers_and_the_cascade_breadth_first",
             t_a_step_reaches_both_handlers_and_the_cascade_breadth_first},
            {"a_step_folds_every_record_in_the_order_reached", t_a_step_folds_every_record_in_the_order_reached},
            {"a_step_journals_the_input_and_every_output", t_a_step_journals_the_input_and_every_output},
            {"a_step_gives_the_same_records_as_a_host_step", t_a_step_gives_the_same_records_as_a_host_step},
            {"step_outputs_lie_at_the_start_of_the_area", t_step_outputs_lie_at_the_start_of_the_area},
            {"a_step_on_a_kind_not_among_the_inputs_is_not_handled",
             t_a_step_on_a_kind_not_among_the_inputs_is_not_handled},
            {"a_step_checks_the_event_as_a_delivery_does", t_a_step_checks_the_event_as_a_delivery_does},
            {"a_refused_step_names_where_it_was_refused", t_a_refused_step_names_where_it_was_refused},
            {"a_refused_step_is_refolded_and_keeps_its_input_and_refusal",
             t_a_refused_step_is_refolded_and_keeps_its_input_and_refusal},
            {"a_refused_step_leaves_its_refusal_record_as_the_output",
             t_a_refused_step_leaves_its_refusal_record_as_the_output},
            {"a_step_that_writes_state_is_refused_and_undone", t_a_step_that_writes_state_is_refused_and_undone},
            {"fold_outputs_after_a_step_does_nothing", t_fold_outputs_after_a_step_does_nothing},
            {"a_step_needs_journal_room_for_a_whole_step", t_a_step_needs_journal_room_for_a_whole_step},
            {"a_step_payload_inside_the_area_is_an_argument_error",
             t_a_step_payload_inside_the_area_is_an_argument_error},
            {"kit_step_arguments", t_kit_step_arguments},
            {"a_step_replaces_the_outputs_of_a_delivery", t_a_step_replaces_the_outputs_of_a_delivery})
