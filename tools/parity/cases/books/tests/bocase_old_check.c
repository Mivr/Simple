#include "tools/parity/cases/books/tests/bocase_old_check.h"

#include <string.h>

#include "tools/parity/cases/books/bocase_goldens.h"
#include "tools/parity/cases/books/bocase_old.h"
#include "tools/parity/cases/books/tests/bocase_report.h"

static bocase_old_work work;
static char dump_room[BOCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const bocase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    bocase_lookup lookup;
    bocase_block golden;
    bocase_block fresh;
    CHECK_EQ_I64(test, bocase_old_run(&work, def), BOCASE_OLD_OK);
    CHECK(test, bocase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, bocase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (bocase_lookup){bundle, base, &room};
    CHECK(test, bocase_bundle_find(&lookup, case_id, &golden));
    fresh = bocase_old_block(&work);
    CHECK_EQ_U64(test, bocase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, bocase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void bocase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, bocase_golden_of(group, &bundle));
    for (size_t index = 0; index < bocase_case_count; index++) {
        if (strcmp(bocase_cases[index].group, group) == 0) {
            check_case(test, &bocase_cases[index], bundle);
        }
    }
}
