#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/chain.h"
#include "lib/rt/evtest/tests/rest.h"

enum { STARTED_ENTRY_BYTES = 48, NOTE_ENTRY_BYTES = 48, SETTLED_ENTRY_BYTES = 64, SHORT_JOURNAL = 512 };

static const int64_t ASKED_AT = 4000000;
static const int64_t STARTED_AT = 9000000;

static evtest_kit kit;
static _Alignas(8) unsigned char short_journal[SHORT_JOURNAL];
static _Alignas(8) unsigned char area[REST_AREA_BYTES];
static _Alignas(8) unsigned char scratch[REST_SCRATCH_BYTES];

static bool open_with_journal(unsigned char *journal, uint32_t bytes, uint32_t parts) {
    evtest_config config = {.system_name = "tower", .subsystem = rest_subsystem(parts, 0),
                            .foreign = &tower_foreign_catalog, .module = "rest.greeter", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = bytes, .step_bytes = REST_STEP_BYTES,
                               .inputs = rest_kit_inputs, .input_count = rest_kit_input_count};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_rc fold_note(uint16_t kind, uint64_t value, int64_t time_us) {
    rest_note note = {.value = value};
    evtest_event event = rest_event(kind, &note, sizeof note, time_us);
    return evtest_kit_fold(&kit, &event);
}

static void t_a_start_after_a_folded_request_settles_it(ctest_t *test) {
    wait_settled unknown = {.ticket = 7, .value = 0, .outcome = WAIT_UNKNOWN, .reserved = 0, .spare = 0};
    evtest_expect expected = {.kind = WAIT_SETTLED, .len = sizeof unknown, .payload = &unknown};
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.waiter", REST_WAITER));
    CHECK_EQ_I64(test, fold_note(WAIT_REQUEST, 7, ASKED_AT), EVTEST_OK);
    CHECK_EQ_U64(test, rest_wait_of(&kit.bench)->open, 1);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, STARTED_AT), EVTEST_OK);
    CHECK(test, evtest_only_output(&kit.bench, &expected));
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 2, STARTED_AT));
    CHECK_EQ_U64(test, rest_wait_of(&kit.bench)->open, 0);
    CHECK_EQ_U64(test, rest_wait_of(&kit.bench)->outcome, WAIT_UNKNOWN);
    CHECK_EQ_U64(test, kit.journal_used, NOTE_ENTRY_BYTES + STARTED_ENTRY_BYTES + SETTLED_ENTRY_BYTES);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 4);
}

static void t_a_start_with_starts_zero_is_an_argument_error(ctest_t *test) {
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 0, STARTED_AT), EVTEST_ARG);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 3);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK_EQ_U64(test, kit.journal_used, STARTED_ENTRY_BYTES + NOTE_ENTRY_BYTES);
    CHECK_EQ_U64(test, rest_copies[0].hellos.starts_seen, 1);
}

static void t_a_start_that_refuses_is_refolded_with_its_input_and_refusal(ctest_t *test) {
    evtest_refusal_info refusal;
    ev_head head;
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, fold_note(REST_HELLO, 6, ASKED_AT), EVTEST_OK);
    rest_knob.refuse_at_starts = 3;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 3, STARTED_AT), EVTEST_REFUSED);
    refusal = evtest_kit_refusal(&kit);
    CHECK_EQ_I64(test, refusal.reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_STR(test, refusal.module, "rest.greeter");
    CHECK_EQ_U64(test, refusal.kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, refusal.emit_kind, WAIT_ASK);
    CHECK_EQ_U64(test, refusal.at_seq, 2);
    CHECK(test, evtest_output(&kit.bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, EV_KIND_STEP_REFUSED);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 2, STARTED_AT));
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 1);
    CHECK_EQ_U64(test, rest_copies[0].hellos.starts_seen, 1);
    CHECK_EQ_U64(test, rest_copies[0].hellos.last_starts, 3);
    CHECK_EQ_U64(test, kit.journal_used, NOTE_ENTRY_BYTES + STARTED_ENTRY_BYTES + 40 + sizeof(ev_step_refused));
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_start_without_journal_room_runs_nothing(ctest_t *test) {
    rest_reset();
    CHECK(test, open_with_journal(short_journal, sizeof short_journal, REST_GREETER));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_MEMORY);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    CHECK_EQ_U64(test, rest_copies[0].hellos.starts_seen, 0);
    CHECK(test, open_with_journal(NULL, 0, REST_GREETER));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_MEMORY);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 1);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_start_refolds_every_state_from_the_journal(ctest_t *test) {
    rest_note unjournaled = {.value = 9};
    evtest_event event = rest_event(REST_HELLO, &unjournaled, sizeof unjournaled, ASKED_AT);
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, evtest_fold(&kit.bench, &event), EVTEST_OK);
    CHECK_EQ_I64(test, fold_note(REST_HELLO, 4, ASKED_AT), EVTEST_OK);
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 2);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_OK);
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 2);
    CHECK_EQ_U64(test, rest_copies[0].hellos.last_hello, 1);
    CHECK_EQ_U64(test, rest_copies[0].hellos.starts_seen, 1);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 2);
}

static void t_a_start_runs_every_handler_in_plan_order(ctest_t *test) {
    ev_head head;
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER | REST_IDLE | REST_WAITER));
    CHECK_EQ_I64(test, fold_note(WAIT_REQUEST, 12, ASKED_AT), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 4, STARTED_AT), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, evtest_output(&kit.bench, 0, &head, NULL));
    CHECK_EQ_U64(test, head.kind, REST_HELLO);
    CHECK(test, evtest_output(&kit.bench, 1, &head, NULL));
    CHECK_EQ_U64(test, head.kind, WAIT_SETTLED);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 2, STARTED_AT));
    CHECK_EQ_U64(test, rest_copies[0].hellos.last_starts, 4);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 5);
}

static void t_a_start_at_an_unknown_time_passes_it_on(ctest_t *test) {
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.waiter", REST_WAITER | REST_GREETER));
    CHECK_EQ_I64(test, fold_note(WAIT_REQUEST, 2, INT64_MIN), EVTEST_OK);
    CHECK_EQ_I64(test, rest_wait_of(&kit.bench)->due_us, INT64_MIN);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, INT64_MIN), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 2, INT64_MIN));
    CHECK_EQ_U64(test, rest_wait_of(&kit.bench)->outcome, WAIT_UNKNOWN);
}

static void t_a_start_clears_the_last_refusal(ctest_t *test) {
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    rest_knob.refuse_at_starts = 1;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_REFUSED);
    rest_knob.refuse_at_starts = 0;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, STARTED_AT), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_NONE);
    CHECK_EQ_I64(test, evtest_refusal(&kit.bench), EV_REFUSED_NONE);
    CHECK_EQ_U64(test, rest_copies[0].hellos.starts_seen, 2);
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 1);
}

static void t_a_start_on_a_spoiled_kit_is_an_argument_error(ctest_t *test) {
    ev_started started = {.starts = 1};
    evtest_event event = rest_event(EV_KIND_STARTED, &started, sizeof started, STARTED_AT);
    rest_reset();
    CHECK(test, open_with_journal(NULL, 0, REST_GREETER));
    rest_knob.refuse_at_starts = 1;
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_REFUSED);
    CHECK(test, evtest_kit_spoiled(&kit));
    rest_knob.refuse_at_starts = 0;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, STARTED_AT), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_UNDECLARED_EMIT);
}

static void t_a_start_with_a_journal_that_does_not_read_back_changes_nothing(ctest_t *test) {
    uint32_t used;
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, fold_note(REST_HELLO, 5, ASKED_AT), EVTEST_OK);
    used = kit.journal_used;
    kit.extra.journal[17] = 1;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, used);
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), 2);
    CHECK_EQ_U64(test, rest_copies[0].hellos.hellos, 1);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_start_cascades_through_the_system(ctest_t *test) {
    ev_head head;
    CHECK(test, chain_open(&kit, "chain.left", CHAIN_ALL | CHAIN_WAKE));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, CHAIN_TIME), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 3);
    CHECK(test, evtest_output(&kit.bench, 2, &head, NULL));
    CHECK_EQ_U64(test, head.kind, CHAIN_HOP3);
    CHECK_EQ_U64(test, head.cause, 3);
    CHECK(test, !evtest_outputs_caused_by(&kit.bench, 1, CHAIN_TIME));
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 3);
    CHECK(test, chain_twin_open(CHAIN_ALL | CHAIN_WAKE));
    CHECK(test, chain_twin_fold_journal(kit.extra.journal, kit.journal_used));
    CHECK(test, chain_twin_same(&kit.bench));
}

static void t_the_fixture_waiter_settles_a_wait_with_its_answer(ctest_t *test) {
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.waiter", REST_WAITER));
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_ASK, 8, ASKED_AT), EVTEST_OK);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_ASK, 9, ASKED_AT), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_I64(test, rest_step_answer(&kit, 9, 70, ASKED_AT + 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_I64(test, rest_step_answer(&kit, 8, 70, ASKED_AT + 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK_EQ_U64(test, rest_copies[0].wait.outcome, WAIT_ANSWERED);
    CHECK_EQ_U64(test, rest_copies[0].wait.value, 70);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_TICK, 1, INT64_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, STARTED_AT), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
}

static void t_kit_start_arguments(ctest_t *test) {
    static evtest_kit closed;
    rest_reset();
    CHECK_EQ_I64(test, evtest_kit_start(NULL, 1, STARTED_AT), EVTEST_ARG);
    CHECK_EQ_I64(test, evtest_kit_start(&closed, 1, STARTED_AT), EVTEST_ARG);
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    kit.bench.next_seq = UINT64_MAX - EV_MAX_STEP_BYTES + 1;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, STARTED_AT), EVTEST_ARG);
    CHECK_EQ_U64(test, kit.journal_used, 0);
    kit.bench.next_seq = UINT64_MAX - EV_MAX_STEP_BYTES;
    CHECK_EQ_I64(test, evtest_kit_start(&kit, UINT64_MAX, INT64_MAX), EVTEST_OK);
    CHECK_EQ_U64(test, rest_copies[0].hellos.last_hello, UINT64_MAX);
}

CTEST_SUITE("kit_start",
            {"a_start_after_a_folded_request_settles_it", t_a_start_after_a_folded_request_settles_it},
            {"a_start_with_starts_zero_is_an_argument_error", t_a_start_with_starts_zero_is_an_argument_error},
            {"a_start_that_refuses_is_refolded_with_its_input_and_refusal",
             t_a_start_that_refuses_is_refolded_with_its_input_and_refusal},
            {"a_start_without_journal_room_runs_nothing", t_a_start_without_journal_room_runs_nothing},
            {"a_start_refolds_every_state_from_the_journal", t_a_start_refolds_every_state_from_the_journal},
            {"a_start_runs_every_handler_in_plan_order",
             t_a_start_runs_every_handler_in_plan_order},
            {"a_start_at_an_unknown_time_passes_it_on", t_a_start_at_an_unknown_time_passes_it_on},
            {"a_start_clears_the_last_refusal", t_a_start_clears_the_last_refusal},
            {"a_start_on_a_spoiled_kit_is_an_argument_error", t_a_start_on_a_spoiled_kit_is_an_argument_error},
            {"a_start_with_a_journal_that_does_not_read_back_changes_nothing",
             t_a_start_with_a_journal_that_does_not_read_back_changes_nothing},
            {"a_start_cascades_through_the_system", t_a_start_cascades_through_the_system},
            {"the_fixture_waiter_settles_a_wait_with_its_answer", t_the_fixture_waiter_settles_a_wait_with_its_answer},
            {"kit_start_arguments", t_kit_start_arguments})
