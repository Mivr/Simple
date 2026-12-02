#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/rest.h"

enum { SENT_VALUE = 5, SENT_TIME_US = 1000, ABSENT = UINT16_MAX };

static _Alignas(8) unsigned char area[REST_AREA_BYTES];
static _Alignas(8) unsigned char scratch[REST_SCRATCH_BYTES];
static _Alignas(8) unsigned char journal[REST_JOURNAL_BYTES];
static evtest bench;
static evtest_kit kit;

static evtest_config numbered(const char *name, uint16_t number) {
    evtest_config config = {.system_name = name, .subsystem = rest_subsystem(REST_TAKER, 0),
                            .foreign = &tower_foreign_catalog, .module = "rest.taker", .area = area,
                            .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = number};
    return config;
}

static evtest_rc open_kit(const char *name, uint16_t number) {
    evtest_config config = numbered(name, number);
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = REST_STEP_BYTES,
                               .inputs = rest_kit_inputs, .input_count = rest_kit_input_count};
    rest_reset();
    return evtest_kit_open(&kit, &config, &extra, NULL);
}

static evtest_rc open_bench(const char *name, uint16_t number) {
    evtest_config config = numbered(name, number);
    rest_reset();
    return evtest_open(&bench, &config, NULL);
}

static evtest_event sent_event(const rest_note *note) {
    evtest_event event = rest_event(REST_SENT, note, sizeof *note, SENT_TIME_US);
    event.stored = true;
    return event;
}

static uint16_t announced(const evtest *target, uint32_t index) {
    rest_took took;
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(target, index, &head, &payload) || head.len != sizeof took) return ABSENT;
    memcpy(&took, payload, sizeof took);
    return took.system;
}

static uint16_t bench_announces(void) {
    rest_note note = {.value = SENT_VALUE};
    evtest_event event = sent_event(&note);
    if (evtest_deliver(&bench, &event) != EVTEST_OK) return ABSENT;
    return announced(&bench, 0);
}

static uint16_t kit_announces(void) {
    rest_note note = {.value = SENT_VALUE};
    evtest_event event = sent_event(&note);
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) return ABSENT;
    return announced(&kit.bench, 0);
}

static bool every_view_is(const evtest *target, uint16_t number) {
    uint16_t count = evplan_instance_count(&target->plan, 0);
    for (uint16_t index = 0; index < count; index++) {
        if (ev_view_system(&evplan_instance_at(&target->plan, 0, index)->view) != number) return false;
    }
    return count > 0;
}

static void t_default_system_number_is_one(ctest_t *test) {
    CHECK_EQ_I64(test, open_bench("tower", 0), EVTEST_OK);
    CHECK(test, every_view_is(&bench, 1));
    CHECK_EQ_U64(test, bench_announces(), 1);
    CHECK_EQ_I64(test, open_kit("tower", 0), EVTEST_OK);
    CHECK_EQ_U64(test, kit_announces(), 1);
    CHECK_EQ_I64(test, open_bench("tower", 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_announces(), 1);
}

static void t_a_bench_of_system_three_sees_three(ctest_t *test) {
    CHECK_EQ_I64(test, open_bench("tower", 3), EVTEST_OK);
    CHECK(test, every_view_is(&bench, 3));
    CHECK_EQ_U64(test, bench_announces(), 3);
    CHECK_EQ_U64(test, bench.plan.systems[0].instance_count, 1);
}

static void t_a_kit_of_system_two_sees_two_after_a_refold(ctest_t *test) {
    const rest_taken *taken;
    uint32_t bytes = 0;
    CHECK_EQ_I64(test, open_kit("tower", 2), EVTEST_OK);
    CHECK_EQ_U64(test, kit_announces(), 2);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK(test, every_view_is(&kit.bench, 2));
    taken = evtest_state(&kit.bench, "rest.taken", &bytes);
    CHECK_EQ_U64(test, bytes, sizeof *taken);
    if (bytes == sizeof *taken) CHECK_EQ_U64(test, taken->last.system, 2);
    CHECK_EQ_U64(test, kit_announces(), 2);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_kit_spoiled(&kit), 0);
    CHECK(test, every_view_is(&kit.bench, 2));
}

static void t_system_number_past_the_cap_is_arg(ctest_t *test) {
    CHECK_EQ_I64(test, open_bench("tower", EV_MAX_SYSTEMS), EVTEST_OK);
    CHECK_EQ_U64(test, bench_announces(), EV_MAX_SYSTEMS);
    CHECK_EQ_I64(test, open_kit("tower", EV_MAX_SYSTEMS), EVTEST_OK);
    CHECK_EQ_U64(test, kit_announces(), EV_MAX_SYSTEMS);
    CHECK_EQ_I64(test, open_bench("tower", EV_MAX_SYSTEMS + 1), EVTEST_ARG);
    CHECK_EQ_I64(test, open_kit("tower", EV_MAX_SYSTEMS + 1), EVTEST_ARG);
    CHECK_EQ_I64(test, open_bench("tower", UINT16_MAX), EVTEST_ARG);
    CHECK_EQ_I64(test, open_kit("tower", UINT16_MAX), EVTEST_ARG);
    CHECK_EQ_I64(test, open_kit("tower", 2), EVTEST_OK);
    CHECK_EQ_U64(test, kit_announces(), 2);
}

static void t_system_number_does_not_depend_on_the_system_name(ctest_t *test) {
    CHECK_EQ_I64(test, open_bench("first", 3), EVTEST_OK);
    CHECK_EQ_U64(test, bench_announces(), 3);
    CHECK_EQ_I64(test, open_kit("second", 2), EVTEST_OK);
    CHECK_EQ_U64(test, kit_announces(), 2);
    CHECK_EQ_I64(test, open_kit("second", 1), EVTEST_OK);
    CHECK_EQ_U64(test, kit_announces(), 1);
}

CTEST_SUITE("system_number",
            {"default_system_number_is_one", t_default_system_number_is_one},
            {"a_bench_of_system_three_sees_three", t_a_bench_of_system_three_sees_three},
            {"a_kit_of_system_two_sees_two_after_a_refold", t_a_kit_of_system_two_sees_two_after_a_refold},
            {"system_number_past_the_cap_is_arg", t_system_number_past_the_cap_is_arg},
            {"system_number_does_not_depend_on_the_system_name", t_system_number_does_not_depend_on_the_system_name})
