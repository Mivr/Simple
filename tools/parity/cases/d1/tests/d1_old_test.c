#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/d1/d1case_goldens.h"
#include "tools/parity/cases/d1/d1case_old.h"

static d1case_old_work work;
static char bundle_room[D1CASE_BUNDLE_BYTES];

static void show_first_difference(core_str_t golden, core_str_t fresh) {
    size_t offset = 0;
    size_t line = 1;
    while (offset < golden.len && offset < fresh.len && golden.ptr[offset] == fresh.ptr[offset]) {
        if (golden.ptr[offset] == '\n') line++;
        offset++;
    }
    fprintf(stderr, "golden and old side differ at line %zu (byte %zu)\n", line, offset);
}

static void check_case(ctest_t *test, const d1case_def *def) {
    core_str_t golden;
    core_buf_t bundle;
    d1case_block block;
    CHECK(test, d1case_golden_of(def->name, &golden));
    CHECK_EQ_I64(test, d1case_old_run(&work, def), D1CASE_OLD_OK);
    block = d1case_old_block(&work);
    CHECK(test, core_buf_init(&bundle, bundle_room, sizeof bundle_room));
    CHECK(test, d1case_bundle_put(&bundle, &block));
    if (!core_str_eq(golden, core_buf_str(&bundle))) {
        fprintf(stderr, "case %s:\n", def->name);
        show_first_difference(golden, core_buf_str(&bundle));
    }
    CHECK(test, core_str_eq(golden, core_buf_str(&bundle)));
}

static void t_the_goldens_are_the_old_apps_answers(ctest_t *test) {
    for (size_t index = 0; index < d1case_case_count; index++) check_case(test, &d1case_cases[index]);
}

CTEST_SUITE("d1_old", {"the_goldens_are_the_old_apps_answers", t_the_goldens_are_the_old_apps_answers})
