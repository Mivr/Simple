#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/rest.h"

evhost_rc rest_host_open_application(const ev_application *application);

static evtest_kit kit;
static rest_record records[REST_RECORDS];
static rest_record far_records[REST_RECORDS];
static uint32_t record_count;
static uint32_t last_input;

static void begin(bool wall_known) {
    rest_reset();
    rest_host_reset(wall_known);
}

static bool refused_at(uint32_t index) {
    const rest_record *next = index + 1u < record_count ? &records[index + 1u] : NULL;
    return next != NULL && next->head.kind == EV_KIND_STEP_REFUSED && next->head.cause == records[index].head.seq;
}

static evtest_rc replay(const rest_record *record) {
    ev_started started;
    evtest_event event = {.kind = record->head.kind, .len = record->head.len, .payload = record->payload,
                          .time_us = record->head.time_us, .stored = record->type == RAWFILE_RECEIVED};
    if (record->head.kind != EV_KIND_STARTED) return evtest_kit_step(&kit, &event);
    memcpy(&started, record->payload, sizeof started);
    return evtest_kit_start(&kit, started.starts, record->head.time_us);
}

static bool kit_replays_the_host_inputs(void) {
    for (uint32_t index = 0; index < record_count; index++) {
        evtest_rc expected = refused_at(index) ? EVTEST_REFUSED : EVTEST_OK;
        if (records[index].head.cause != 0) continue;
        last_input = index;
        if (replay(&records[index]) != expected) return false;
    }
    return record_count > 0;
}

static void check_kit_is_the_host(ctest_t *test, const char *module, uint32_t parts) {
    record_count = rest_host_walk(TOWER, records, REST_RECORDS);
    if (record_count > REST_RECORDS) record_count = 0;
    CHECK(test, record_count > 0);
    CHECK(test, rest_open(&kit, module, parts));
    CHECK(test, kit_replays_the_host_inputs());
    CHECK(test, rest_journal_is(&kit, records, record_count));
    CHECK(test, rest_outputs_are(&kit.bench, &records[last_input + 1u], record_count - last_input - 1u));
    CHECK(test, rest_states_same());
    if (record_count > 0) CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), records[record_count - 1u].head.seq + 1u);
}

static void open_and_close(ctest_t *test, uint32_t parts) {
    CHECK_EQ_I64(test, rest_host_open(parts), EVHOST_OK);
    rest_host_close();
}

static void ask_and_close(ctest_t *test, uint32_t parts, uint64_t ticket) {
    rest_note ask = {.value = ticket};
    CHECK_EQ_I64(test, rest_host_open(parts), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_push(TOWER, WAIT_ASK, &ask, sizeof ask), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_drain(), EVHOST_IDLE);
    rest_host_close();
}

static void t_a_start_that_emits_is_the_host_start(ctest_t *test) {
    begin(true);
    open_and_close(test, REST_GREETER);
    open_and_close(test, REST_GREETER);
    check_kit_is_the_host(test, "rest.greeter", REST_GREETER);
    CHECK_EQ_U64(test, record_count, 4);
    CHECK_EQ_U64(test, records[3].head.kind, REST_HELLO);
    CHECK_EQ_I64(test, records[2].head.time_us, rest_wall_us(REST_WALL_SECONDS, REST_WALL_MS));
    CHECK_EQ_U64(test, rest_copies[0].hellos.last_starts, 2);
}

static void t_a_start_that_changes_nothing_is_the_host_start(ctest_t *test) {
    begin(true);
    open_and_close(test, REST_IDLE);
    open_and_close(test, REST_IDLE);
    check_kit_is_the_host(test, "rest.idle", REST_IDLE);
    CHECK_EQ_U64(test, record_count, 2);
    CHECK_EQ_U64(test, records[1].head.kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
}

static void t_a_start_that_settles_a_wait_is_the_host_start(ctest_t *test) {
    begin(true);
    ask_and_close(test, REST_WAITER, 7);
    open_and_close(test, REST_WAITER);
    check_kit_is_the_host(test, "rest.waiter", REST_WAITER);
    CHECK_EQ_U64(test, record_count, 5);
    CHECK_EQ_U64(test, records[4].head.kind, WAIT_SETTLED);
    CHECK_EQ_U64(test, rest_copies[0].wait.outcome, WAIT_UNKNOWN);
    CHECK_EQ_U64(test, rest_copies[0].wait.open, 0);
}

static void t_two_instances_handle_the_start_in_the_host_order(ctest_t *test) {
    uint32_t parts = REST_GREETER | REST_IDLE | REST_WAITER;
    begin(true);
    ask_and_close(test, parts, 9);
    open_and_close(test, parts);
    check_kit_is_the_host(test, "rest.waiter", parts);
    CHECK_EQ_U64(test, record_count, 7);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK_EQ_U64(test, records[5].head.kind, REST_HELLO);
    CHECK_EQ_U64(test, records[6].head.kind, WAIT_SETTLED);
}

static void t_a_start_at_an_unknown_time_is_the_host_start(ctest_t *test) {
    uint32_t parts = REST_GREETER | REST_WAITER;
    begin(false);
    ask_and_close(test, parts, 3);
    open_and_close(test, parts);
    check_kit_is_the_host(test, "rest.greeter", parts);
    CHECK_EQ_I64(test, records[record_count - 1u].head.time_us, INT64_MIN);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, records[last_input].head.seq, INT64_MIN));
}

static void t_a_refused_start_is_the_host_refused_start(ctest_t *test) {
    uint32_t parts = REST_GREETER | REST_WAITER;
    begin(true);
    ask_and_close(test, parts, 5);
    rest_knob.refuse_at_starts = 2;
    open_and_close(test, parts);
    check_kit_is_the_host(test, "rest.greeter", parts);
    CHECK_EQ_U64(test, records[record_count - 1u].head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_refusal(&kit).reason, EV_REFUSED_UNDECLARED_EMIT);
    CHECK_EQ_U64(test, rest_copies[0].wait.open, 1);
    CHECK_EQ_U64(test, rest_copies[0].hellos.starts_seen, 2);
}

static void t_a_routed_input_is_the_host_received_step(ctest_t *test) {
    rest_note push = {.value = 41};
    rest_took took;
    uint32_t far_count;
    begin(true);
    CHECK_EQ_I64(test, rest_host_open(REST_TAKER), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_push(FAR, DOCK_PUSH, &push, sizeof push), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_drain(), EVHOST_IDLE);
    rest_host_close();
    far_count = rest_host_walk(FAR, far_records, REST_RECORDS);
    check_kit_is_the_host(test, "rest.taker", REST_TAKER);
    CHECK_EQ_U64(test, record_count, 3);
    CHECK_EQ_U64(test, far_count, 3);
    CHECK_EQ_U64(test, records[1].type, RAWFILE_RECEIVED);
    memcpy(&took, records[2].payload, sizeof took);
    CHECK_EQ_I64(test, took.time_us, far_records[2].head.time_us);
    CHECK_EQ_I64(test, took.time_us, rest_wall_us(REST_WALL_SECONDS, REST_WALL_MS));
    CHECK_EQ_U64(test, took.seq, 2);
    CHECK_EQ_U64(test, took.cause, 0);
    CHECK_EQ_U64(test, took.system, 1);
    CHECK_EQ_U64(test, took.value, 41);
}

static void t_a_delivery_folded_whole_is_the_host_step(ctest_t *test) {
    rest_knock knock = {.count = 3, .reserved = 0};
    evtest_event event;
    begin(true);
    CHECK_EQ_I64(test, rest_host_open(REST_GREETER), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_push(TOWER, REST_KNOCK, &knock, sizeof knock), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_drain(), EVHOST_IDLE);
    rest_host_close();
    record_count = rest_host_walk(TOWER, records, REST_RECORDS);
    CHECK_EQ_U64(test, record_count, 6);
    CHECK(test, rest_open(&kit, "rest.greeter", REST_GREETER));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, records[0].head.time_us), EVTEST_OK);
    event = rest_event(REST_KNOCK, &knock, sizeof knock, records[2].head.time_us);
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_delivery(&kit, &event), EVTEST_OK);
    CHECK(test, rest_journal_is(&kit, records, record_count));
    CHECK(test, rest_outputs_are(&kit.bench, &records[3], 3));
    CHECK(test, rest_states_same());
}

enum { SECOND = 1, SECOND_NUMBER = 2, SECOND_INBOX_BYTES = 64, SECOND_INBOX_INPUTS = 8 };

static _Alignas(8) unsigned char second_area[REST_AREA_BYTES];
static _Alignas(8) unsigned char second_scratch[REST_SCRATCH_BYTES];
static _Alignas(8) unsigned char second_journal[REST_JOURNAL_BYTES];

static void announce_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started started;
    rest_took took;
    unsigned char *place;
    memcpy(&started, payload, sizeof started);
    took = (rest_took){.value = started.starts, .seq = head->seq, .cause = head->cause, .time_us = head->time_us,
                       .len = head->len, .system = ev_view_system(view), .base = ev_view_base(view)};
    place = ev_reserve(out, REST_TOOK, sizeof took);
    if (place == NULL) return;
    memcpy(place, &took, sizeof took);
    ev_commit(out);
}

static const ev_emit announce_emits[] = {{.kind = REST_TOOK, .most = 1, .entry = &rest_took_entry}};

static const ev_handler announce_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = announce_started, .emits = announce_emits, .emit_count = 1},
};

static void fold_announced(void *state, const ev_head *head, const unsigned char *payload) {
    rest_taken *taken = state;
    (void)head;
    if (taken->count < UINT64_MAX) taken->count++;
    memcpy(&taken->last, payload, sizeof taken->last);
}

static const ev_fold announce_folds[] = {
    {.kind = REST_TOOK, .least = sizeof(rest_took), .entry = &rest_took_entry, .fold = fold_announced},
};

static const ev_selector announce_selectors[] = {
    {.name = "rest.taken", .offset = 0, .bytes = sizeof(rest_taken), .folds = announce_folds, .fold_count = 1},
};

static const ev_module announce_module = {.name = "rest.announcer", .handlers = announce_handlers,
                                          .handler_count = 1, .selectors = announce_selectors,
                                          .selector_count = 1, .state_bytes = sizeof(rest_taken)};

static ev_instance announce_instances[2];
static ev_subsystem announce_subsystems[2];

static const ev_subsystem *announce_of(uint32_t copy) {
    announce_instances[copy] = (ev_instance){.module = &announce_module, .state = &rest_copies[copy].taken,
                                             .state_bytes = sizeof(rest_taken)};
    announce_subsystems[copy] = (ev_subsystem){.name = "rest", .catalog = &tower_rest_catalog,
                                               .instances = &announce_instances[copy], .instance_count = 1};
    return &announce_subsystems[copy];
}

static const ev_instance front_instances[] = {
    {.module = &dock_sender_module, .state = &rest_copies[1].dock, .state_bytes = sizeof(dock_book)},
};

static const ev_subsystem front_subsystems[] = {
    {.name = "dock", .catalog = &far_dock_catalog, .instances = front_instances, .instance_count = 1},
};

static const ev_kind_ref front_inputs[] = {{.kind = DOCK_PUSH, .entry = &dock_push_entry}};

static const ev_system front_system = {.name = "front", .subsystems = front_subsystems, .subsystem_count = 1,
                                       .inputs = front_inputs, .input_count = 1, .step_bytes = REST_STEP_BYTES,
                                       .inbox_bytes = SECOND_INBOX_BYTES, .inbox_inputs = SECOND_INBOX_INPUTS};

static ev_system idle_front;
static ev_system second_system;
static const ev_system *second_systems[2];
static ev_route second_routes[1];
static ev_application second_application;

static const ev_system *front_of(bool routed) {
    idle_front = (ev_system){.name = "front", .subsystems = rest_subsystem(REST_IDLE, 0), .subsystem_count = 1,
                             .step_bytes = REST_STEP_BYTES};
    return routed ? &front_system : &idle_front;
}

static const ev_application *second_of(const ev_subsystem *subsystem, bool routed) {
    second_system = (ev_system){.name = "tower", .subsystems = subsystem, .subsystem_count = 1,
                                .foreign = routed ? &tower_foreign_catalog : NULL, .step_bytes = REST_STEP_BYTES};
    second_routes[0] = (ev_route){.from = 0, .from_kind = DOCK_SENT, .into = SECOND, .into_kind = REST_SENT,
                                  .entry = &dock_sent_entry};
    second_systems[0] = front_of(routed);
    second_systems[SECOND] = &second_system;
    second_application = (ev_application){.name = "second", .systems = second_systems, .system_count = 2,
                                           .routes = routed ? second_routes : NULL, .route_count = routed ? 1 : 0};
    return &second_application;
}

static bool open_second_kit(const ev_subsystem *subsystem, const char *module) {
    evtest_config config = {.system_name = "tower", .subsystem = subsystem, .foreign = &tower_foreign_catalog,
                            .module = module, .area = second_area, .area_bytes = sizeof second_area,
                            .scratch = second_scratch, .scratch_bytes = sizeof second_scratch,
                            .system_number = SECOND_NUMBER};
    evtest_kit_config extra = {.journal = second_journal, .journal_bytes = sizeof second_journal,
                               .step_bytes = REST_STEP_BYTES, .inputs = rest_kit_inputs,
                               .input_count = rest_kit_input_count};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void check_kit_is_the_second_system_host(ctest_t *test) {
    record_count = rest_host_walk(SECOND, records, REST_RECORDS);
    if (record_count > REST_RECORDS) record_count = 0;
    CHECK(test, record_count > 0);
    if (record_count == 0) return;
    CHECK(test, kit_replays_the_host_inputs());
    CHECK(test, rest_journal_is(&kit, records, record_count));
    CHECK(test, rest_outputs_are(&kit.bench, &records[last_input + 1u], record_count - last_input - 1u));
    CHECK_EQ_U64(test, evtest_next_seq(&kit.bench), records[record_count - 1u].head.seq + 1u);
}

static void check_took_of_system_two(ctest_t *test, const rest_record *record, uint64_t value) {
    rest_took took;
    memcpy(&took, record->payload, sizeof took);
    CHECK_EQ_U64(test, record->head.kind, REST_TOOK);
    CHECK_EQ_U64(test, took.system, SECOND_NUMBER);
    CHECK_EQ_U64(test, took.base, EV_SCOPE_KINDS);
    CHECK_EQ_U64(test, took.value, value);
}

static void t_roll_as_the_second_system_announces_two_as_the_host_does(ctest_t *test) {
    begin(true);
    CHECK_EQ_I64(test, rest_host_open_application(second_of(announce_of(1), false)), EVHOST_OK);
    rest_host_close();
    CHECK(test, open_second_kit(announce_of(0), "rest.announcer"));
    check_kit_is_the_second_system_host(test);
    CHECK_EQ_U64(test, record_count, 2);
    check_took_of_system_two(test, &records[1], 1);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, rest_states_same());
    CHECK_EQ_U64(test, rest_copies[0].taken.last.system, SECOND_NUMBER);
}

static void t_a_routed_input_steps_as_the_host_steps_it_in_system_two(ctest_t *test) {
    rest_note push = {.value = 41};
    begin(true);
    CHECK_EQ_I64(test, rest_host_open_application(second_of(rest_subsystem(REST_TAKER, 1), true)), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_push(TOWER, DOCK_PUSH, &push, sizeof push), EVHOST_OK);
    CHECK_EQ_I64(test, rest_host_drain(), EVHOST_IDLE);
    rest_host_close();
    CHECK(test, open_second_kit(rest_subsystem(REST_TAKER, 0), "rest.taker"));
    check_kit_is_the_second_system_host(test);
    CHECK_EQ_U64(test, record_count, 3);
    CHECK_EQ_U64(test, records[1].type, RAWFILE_RECEIVED);
    check_took_of_system_two(test, &records[2], 41);
    CHECK(test, rest_states_same());
    CHECK_EQ_U64(test, rest_copies[0].taken.last.system, SECOND_NUMBER);
}

CTEST_SUITE("kit_host",
            {"a_start_that_emits_is_the_host_start", t_a_start_that_emits_is_the_host_start},
            {"a_start_that_changes_nothing_is_the_host_start", t_a_start_that_changes_nothing_is_the_host_start},
            {"a_start_that_settles_a_wait_is_the_host_start", t_a_start_that_settles_a_wait_is_the_host_start},
            {"two_instances_handle_the_start_in_the_host_order", t_two_instances_handle_the_start_in_the_host_order},
            {"a_start_at_an_unknown_time_is_the_host_start", t_a_start_at_an_unknown_time_is_the_host_start},
            {"a_refused_start_is_the_host_refused_start", t_a_refused_start_is_the_host_refused_start},
            {"a_routed_input_is_the_host_received_step", t_a_routed_input_is_the_host_received_step},
            {"a_delivery_folded_whole_is_the_host_step", t_a_delivery_folded_whole_is_the_host_step},
            {"roll_as_the_second_system_announces_two_as_the_host_does",
             t_roll_as_the_second_system_announces_two_as_the_host_does},
            {"a_routed_input_steps_as_the_host_steps_it_in_system_two",
             t_a_routed_input_steps_as_the_host_steps_it_in_system_two})
