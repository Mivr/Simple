#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/viva/vvcase_goldens.h"
#include "tools/parity/cases/viva/vvcase_old.h"

static vvcase_old_work work;
static char bundle_room[VVCASE_BUNDLE_BYTES];

static void show_first_difference(core_str_t golden, core_str_t fresh) {
    size_t offset = 0;
    size_t line = 1;
    while (offset < golden.len && offset < fresh.len && golden.ptr[offset] == fresh.ptr[offset]) {
        if (golden.ptr[offset] == '\n') line++;
        offset++;
    }
    fprintf(stderr, "golden and old side differ at line %zu (byte %zu)\n", line, offset);
}

static void check_case(ctest_t *test, const vvcase_def *def) {
    core_str_t golden;
    core_buf_t bundle;
    vvcase_block block;
    CHECK(test, vvcase_golden_of(def->name, &golden));
    CHECK_EQ_I64(test, vvcase_old_run(&work, def), VVCASE_OLD_OK);
    block = vvcase_old_block(&work);
    CHECK(test, core_buf_init(&bundle, bundle_room, sizeof bundle_room));
    CHECK(test, vvcase_bundle_put(&bundle, &block));
    if (!core_str_eq(golden, core_buf_str(&bundle))) {
        fprintf(stderr, "case %s:\n", def->name);
        show_first_difference(golden, core_buf_str(&bundle));
    }
    CHECK(test, core_str_eq(golden, core_buf_str(&bundle)));
}

static void t_the_goldens_are_the_old_apps_answers(ctest_t *test) {
    for (size_t index = 0; index < vvcase_case_count; index++) check_case(test, &vvcase_cases[index]);
}

CTEST_SUITE("viva_old", {"the_goldens_are_the_old_apps_answers", t_the_goldens_are_the_old_apps_answers})
