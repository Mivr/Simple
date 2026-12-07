#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/demo_front/system/tests/front_rig.h"

enum { KINDS = 512, REFS = 1024, INSTANCES = 32 };

static evplan plan;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];

static bool build_plan(void) {
    evwire_report report;
    evplan_args args = {.application = &demo_front_rig_application, .mode = EVWIRE_STRICT,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    return evplan_build(&plan, &args, &report) == EVPLAN_OK;
}

static const evplan_instance *instance_named(uint16_t system, const char *name) {
    for (uint16_t number = 0; number < evplan_instance_count(&plan, system); number++) {
        const evplan_instance *instance = evplan_instance_at(&plan, system, number);
        if (instance != NULL && strcmp(instance->module->name, name) == 0) return instance;
    }
    return NULL;
}

static void check_own(ctest_t *test, const evplan_instance *instance, call_address own) {
    CHECK(test, instance != NULL);
    if (instance == NULL) return;
    CHECK_EQ_U64(test, own.system, instance->system + 1u);
    CHECK_EQ_U64(test, own.slot, instance->scope);
    CHECK_EQ_U64(test, own.system, 3);
    CHECK_EQ_U64(test, own.slot, 1);
}

static void t_endpoints_own_address_matches_the_plan(ctest_t *test) {
    const evplan_instance *instance = NULL;
    const endpoints_state *initial = NULL;
    CHECK(test, build_plan());
    instance = instance_named(RIG_FRONT, "endpoints.table");
    CHECK(test, instance != NULL && instance->initial != NULL);
    if (instance == NULL || instance->initial == NULL) return;
    initial = instance->initial;
    check_own(test, instance, initial->own);
}

static void t_declare_rows_own_address_matches_the_plan(ctest_t *test) {
    const evplan_instance *instance = NULL;
    const declare_state *initial = NULL;
    CHECK(test, build_plan());
    instance = instance_named(RIG_FRONT, "declare.rows");
    CHECK(test, instance != NULL && instance->initial != NULL);
    if (instance == NULL || instance->initial == NULL) return;
    initial = instance->initial;
    check_own(test, instance, initial->progress.own);
}

static void t_the_standin_declares_from_its_own_address(ctest_t *test) {
    const evplan_instance *instance = NULL;
    const declare_state *initial = NULL;
    CHECK(test, build_plan());
    instance = instance_named(RIG_STANDIN, "declare.rows");
    CHECK(test, instance != NULL && instance->initial != NULL);
    if (instance == NULL || instance->initial == NULL) return;
    initial = instance->initial;
    CHECK_EQ_U64(test, initial->progress.own.system, instance->system + 1u);
    CHECK_EQ_U64(test, initial->progress.own.slot, instance->scope);
}

CTEST_SUITE("front_own",
            {"endpoints_own_address_matches_the_plan", t_endpoints_own_address_matches_the_plan},
            {"declare_rows_own_address_matches_the_plan", t_declare_rows_own_address_matches_the_plan},
            {"the_standin_declares_from_its_own_address", t_the_standin_declares_from_its_own_address})
