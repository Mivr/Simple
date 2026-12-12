#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/evwire/tests/expect.h"
#include "lib/rt/evwire/tests/fixtures/bulk.h"
#include "lib/rt/evwire/tests/fixtures/fixtures.h"

enum { NONE = EVWIRE_NONE, BULK_KIND = EV_SCOPE_KINDS };

typedef struct cap_place {
    uint16_t subsystem;
    uint16_t instance;
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
} cap_place;

static void over(ctest_t *test, const ev_application *application, uint16_t system, const cap_place *place) {
    evwire_args args = {.application = application, .mode = EVWIRE_STRICT};
    evwire_report report;
    CHECK_EQ_I64(test, evwire_check(&args, &report), EVWIRE_TOO_MANY);
    CHECK_EQ_U64(test, report.system, system);
    CHECK_EQ_U64(test, report.subsystem, place->subsystem);
    CHECK_EQ_U64(test, report.instance, place->instance);
    CHECK_EQ_U64(test, report.kind, place->kind);
    CHECK_EQ_U64(test, report.other, place->other);
    CHECK_EQ_U64(test, report.bytes, place->bytes);
    CHECK_EQ_U64(test, report.limit, place->limit);
}

static void module_over(ctest_t *test, const ev_application *application, uint64_t bytes, uint64_t limit) {
    const cap_place place = {0, 0, NONE, NONE, bytes, limit};
    over(test, application, 0, &place);
}

static void t_six_subsystems_too_many_five_pass(ctest_t *test) {
    wide_parts *wide = wide_build();
    const cap_place place = {NONE, NONE, NONE, NONE, 6, 5};
    wide->system.subsystem_count = 5;
    expect_passes(test, &wide->application);
    wide->system.subsystem_count = 6;
    over(test, &wide->application, 0, &place);
}

static void t_twenty_one_instances_with_generic_too_many_twenty_pass(ctest_t *test) {
    wide_parts *wide = wide_build();
    const cap_place place = {0, NONE, NONE, NONE, 21, 20};
    wide->subsystems[0].instance_count = 20;
    expect_passes(test, &wide->application);
    wide->subsystems[0].instance_count = 21;
    over(test, &wide->application, 0, &place);
}

static void t_nine_shared_too_many_eight_pass(ctest_t *test) {
    wide_parts *wide = wide_build();
    const cap_place place = {NONE, NONE, NONE, NONE, 9, 8};
    wide->system.shared_count = 8;
    expect_passes(test, &wide->application);
    wide->system.shared_count = 9;
    over(test, &wide->application, 0, &place);
}

static void t_seventeen_systems_too_many_sixteen_pass(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    const cap_place place = {NONE, NONE, NONE, NONE, 17, 16};
    bulk->application.system_count = 16;
    expect_passes(test, &bulk->application);
    bulk->application.system_count = 17;
    over(test, &bulk->application, NONE, &place);
}

static void t_routes_inputs_and_outlets_past_256(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    const cap_place routes = {NONE, NONE, NONE, NONE, 257, 256};
    bulk->application.system_count = 2;
    bulk->application.route_count = 256;
    bulk->systems[0].input_count = 256;
    bulk->systems[0].outlet_count = 256;
    expect_passes(test, &bulk->application);
    bulk->application.route_count = 257;
    over(test, &bulk->application, NONE, &routes);
    bulk->application.route_count = 256;
    bulk->systems[0].input_count = 257;
    over(test, &bulk->application, 0, &routes);
    bulk->systems[0].input_count = 256;
    bulk->systems[0].outlet_count = 257;
    over(test, &bulk->application, 0, &routes);
}

static void t_handlers_past_64_and_emits_past_16(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    const cap_place emits = {0, 0, NONE, 0, 17, 16};
    bulk->module.handler_count = 64;
    expect_passes(test, &bulk->application);
    bulk->module.handler_count = 65;
    module_over(test, &bulk->application, 65, 64);
    bulk->module.handler_count = 1;
    bulk->handlers[0].emits = bulk->emits;
    bulk->handlers[0].emit_count = 16;
    expect_passes(test, &bulk->application);
    bulk->handlers[0].emit_count = 17;
    over(test, &bulk->application, 0, &emits);
}

static void t_most_zero_or_past_64(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    cap_place place = {0, 0, BULK_KIND, 0, 0, 64};
    bulk->module.handler_count = 1;
    bulk->handlers[0].emits = bulk->emits;
    bulk->handlers[0].emit_count = 1;
    bulk->emits[0].most = 64;
    expect_passes(test, &bulk->application);
    bulk->emits[0].most = 0;
    over(test, &bulk->application, 0, &place);
    bulk->emits[0].most = 65;
    place.bytes = 65;
    over(test, &bulk->application, 0, &place);
}

static void t_group_most_zero_or_past_64(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    cap_place place = {0, 0, BULK_KIND, 0, 0, 64};
    bulk->module.handler_count = 1;
    bulk->handlers[0].emits = bulk->emits;
    bulk->handlers[0].emit_count = 1;
    bulk->emits[0].most = 1;
    bulk->emits[0].group = 1;
    bulk->emits[0].group_most = 64;
    expect_passes(test, &bulk->application);
    bulk->emits[0].group_most = 0;
    over(test, &bulk->application, 0, &place);
    bulk->emits[0].group_most = 65;
    place.bytes = 65;
    over(test, &bulk->application, 0, &place);
}

static void t_reads_past_16_and_selectors_past_8(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    bulk->module.read_count = 16;
    bulk->module.selector_count = 8;
    bulk->module.state_bytes = 64;
    bulk->instance.state_bytes = 64;
    expect_passes(test, &bulk->application);
    bulk->module.read_count = 17;
    module_over(test, &bulk->application, 17, 16);
    bulk->module.read_count = 16;
    bulk->module.selector_count = 9;
    module_over(test, &bulk->application, 9, 8);
}

static void t_folds_past_64_in_one_selector(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    const cap_place place = {0, 0, NONE, 0, 65, 64};
    bulk->module.selector_count = 1;
    bulk->module.state_bytes = 8;
    bulk->instance.state_bytes = 8;
    bulk->selectors[0].folds = bulk->folds;
    bulk->selectors[0].fold_count = 64;
    expect_passes(test, &bulk->application);
    bulk->selectors[0].fold_count = 65;
    over(test, &bulk->application, 0, &place);
}

static void t_slots_and_binds_past_64(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    bulk->module.slot_count = 64;
    bulk->instance.bind_count = 64;
    expect_passes(test, &bulk->application);
    bulk->instance.bind_count = 65;
    module_over(test, &bulk->application, 65, 64);
    bulk->instance.bind_count = 64;
    bulk->module.slot_count = 65;
    module_over(test, &bulk->application, 65, 64);
}

static void t_state_and_scratch_past_their_caps(ctest_t *test) {
    bulk_parts *bulk = bulk_build();
    bulk->module.state_bytes = EV_MAX_STATE_BYTES;
    bulk->instance.state_bytes = EV_MAX_STATE_BYTES;
    bulk->module.scratch_bytes = EV_MAX_SCRATCH_BYTES;
    expect_passes(test, &bulk->application);
    bulk->module.scratch_bytes = EV_MAX_SCRATCH_BYTES + 1;
    module_over(test, &bulk->application, EV_MAX_SCRATCH_BYTES + 1, EV_MAX_SCRATCH_BYTES);
    bulk->module.scratch_bytes = 0;
    bulk->module.state_bytes = EV_MAX_STATE_BYTES + 1;
    module_over(test, &bulk->application, EV_MAX_STATE_BYTES + 1, EV_MAX_STATE_BYTES);
    bulk->instance.state_bytes = EV_MAX_STATE_BYTES + 1;
    module_over(test, &bulk->application, EV_MAX_STATE_BYTES + 1, EV_MAX_STATE_BYTES);
}

CTEST_SUITE("evwire_caps",
            {"six_subsystems_too_many_five_pass", t_six_subsystems_too_many_five_pass},
            {"twenty_one_instances_with_generic_too_many_twenty_pass",
             t_twenty_one_instances_with_generic_too_many_twenty_pass},
            {"nine_shared_too_many_eight_pass", t_nine_shared_too_many_eight_pass},
            {"seventeen_systems_too_many_sixteen_pass", t_seventeen_systems_too_many_sixteen_pass},
            {"routes_inputs_and_outlets_past_256", t_routes_inputs_and_outlets_past_256},
            {"handlers_past_64_and_emits_past_16", t_handlers_past_64_and_emits_past_16},
            {"most_zero_or_past_64", t_most_zero_or_past_64},
            {"group_most_zero_or_past_64", t_group_most_zero_or_past_64},
            {"reads_past_16_and_selectors_past_8", t_reads_past_16_and_selectors_past_8},
            {"folds_past_64_in_one_selector", t_folds_past_64_in_one_selector},
            {"slots_and_binds_past_64", t_slots_and_binds_past_64},
            {"state_and_scratch_past_their_caps", t_state_and_scratch_past_their_caps})
