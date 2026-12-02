#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/src/evtest_internal.h"

static bool aligned(const void *place) {
    return (uintptr_t)place % EV_ALIGN == 0;
}

static bool names_hold(const evtest_config *config) {
    if (config->system_name == NULL || config->subsystem == NULL) return false;
    return config->module != NULL;
}

static bool memory_holds(const evtest_config *config) {
    if (config->area == NULL || !aligned(config->area)) return false;
    if (config->area_bytes < EV_STEP_REFUSAL_BYTES) return false;
    if (config->scratch == NULL) return config->scratch_bytes == 0;
    return aligned(config->scratch);
}

static bool config_holds(const evtest_config *config) {
    if (!names_hold(config) || !memory_holds(config)) return false;
    return config->shared != NULL || config->shared_count == 0;
}

static void clean_report(evwire_report *report) {
    if (report == NULL) return;
    memset(report, 0, sizeof *report);
    report->system = EVWIRE_NONE;
    report->subsystem = EVWIRE_NONE;
    report->instance = EVWIRE_NONE;
    report->kind = EVWIRE_NONE;
    report->other = EVWIRE_NONE;
    report->catalog = (evcat_report){EVCAT_OK, EVCAT_NO_INDEX, EVCAT_NO_INDEX, false};
}

static void describe(evtest *bench, const evtest_config *given) {
    evtest_config copy = *given;
    const evtest_config *config = &copy;
    uint32_t step_bytes = config->area_bytes < EV_MAX_STEP_BYTES ? config->area_bytes : EV_MAX_STEP_BYTES;
    memset(bench, 0, sizeof *bench);
    bench->config = copy;
    bench->system = (ev_system){.name = config->system_name, .subsystems = config->subsystem, .subsystem_count = 1,
                                .foreign = config->foreign, .shared = config->shared,
                                .shared_count = config->shared_count, .step_bytes = step_bytes};
    bench->systems[0] = &bench->system;
    bench->application = (ev_application){.name = "bench", .systems = bench->systems, .system_count = 1};
    bench->instance = EVPLAN_NONE;
    bench->next_seq = 1;
}

static evtest_rc build(evtest *bench, evwire_report *report) {
    evplan_args args = {.application = &bench->application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = bench->kinds, .kind_cap = EVTEST_MAX_KINDS, .refs = bench->refs,
                                   .ref_cap = EVTEST_MAX_REFS, .instances = bench->instances,
                                   .instance_cap = EVTEST_MAX_INSTANCES}};
    evplan_rc built = evplan_build(&bench->plan, &args, report);
    if (built == EVPLAN_OK) return EVTEST_OK;
    if (built == EVPLAN_ARG) return EVTEST_ARG;
    return built == EVPLAN_MEMORY ? EVTEST_MEMORY : EVTEST_WIRING;
}

static bool name_is(const ev_module *module, const char *name) {
    return module != NULL && module->name != NULL && strncmp(module->name, name, EV_MAX_NAME_BYTES + 1) == 0;
}

static bool seat_module(evtest *bench) {
    uint16_t count = evplan_instance_count(&bench->plan, EVTEST_SYSTEM);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *found = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, number);
        if (found == NULL || !name_is(found->module, bench->config.module)) continue;
        bench->instance = number;
        return true;
    }
    return false;
}

static bool scratch_holds(const evtest *bench) {
    uint16_t count = evplan_instance_count(&bench->plan, EVTEST_SYSTEM);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *found = evplan_instance_at(&bench->plan, EVTEST_SYSTEM, number);
        if (found == NULL || found->module == NULL) return false;
        if (found->module->scratch_bytes > bench->config.scratch_bytes) return false;
    }
    return true;
}

evtest_rc evtest_open(evtest *bench, const evtest_config *config, evwire_report *report) {
    evtest_rc result;
    clean_report(report);
    if (bench == NULL) return EVTEST_ARG;
    bench->plan.built = false;
    if (config == NULL || !config_holds(config)) return EVTEST_ARG;
    describe(bench, config);
    result = build(bench, report);
    if (result != EVTEST_OK) return result;
    if (!seat_module(bench) || !scratch_holds(bench)) {
        bench->plan.built = false;
        return EVTEST_ARG;
    }
    memset(bench->config.area, 0, bench->config.area_bytes);
    return EVTEST_OK;
}
