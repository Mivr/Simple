#include "tools/parity/cases/calendar/tests/calcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/calendar/calcase_goldens.h"
#include "tools/parity/cases/calendar/calcase_old.h"
#include "tools/parity/cases/calendar/tests/calcase_report.h"

static calcase_old_work work;

static void check_case(ctest_t *test, const calcase_case_def *def, core_str_t bundle) {
    core_str_t case_id;
    calcase_block golden;
    calcase_block fresh;
    CHECK_EQ_I64(test, calcase_old_run(&work, def), CALCASE_OLD_OK);
    CHECK(test, calcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, calcase_bundle_find(bundle, case_id, &golden));
    fresh = calcase_old_block(&work);
    CHECK_EQ_U64(test, calcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, calcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void calcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, calcase_golden_of(group, &bundle));
    for (size_t index = 0; index < calcase_case_count; index++) {
        if (strcmp(calcase_cases[index].group, group) == 0) {
            check_case(test, &calcase_cases[index], bundle);
        }
    }
}
