#include "tools/parity/cases/people/tests/people_old_check.h"

#include <string.h>

#include "tools/parity/cases/people/people_goldens.h"
#include "tools/parity/cases/people/people_old.h"
#include "tools/parity/cases/people/tests/people_report.h"

static people_old_work work;

static void check_case(ctest_t *test, const people_case_def *def, core_str_t bundle) {
    core_str_t case_id;
    people_block golden;
    people_block fresh;
    CHECK_EQ_I64(test, people_old_run(&work, def), PEOPLE_OLD_OK);
    CHECK(test, people_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, people_bundle_find(bundle, case_id, &golden));
    fresh = people_old_block(&work);
    CHECK_EQ_U64(test, people_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, people_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void people_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, people_golden_of(group, &bundle));
    for (size_t index = 0; index < people_case_count; index++) {
        if (strcmp(people_cases[index].group, group) == 0) {
            check_case(test, &people_cases[index], bundle);
        }
    }
}
