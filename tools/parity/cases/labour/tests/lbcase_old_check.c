#include "tools/parity/cases/labour/tests/lbcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/labour/lbcase_goldens.h"
#include "tools/parity/cases/labour/lbcase_old.h"
#include "tools/parity/cases/labour/tests/lbcase_report.h"

static lbcase_old_work work;
static char dump_room[LBCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const lbcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    lbcase_lookup lookup;
    lbcase_block golden;
    lbcase_block fresh;
    CHECK_EQ_I64(test, lbcase_old_run(&work, def), LBCASE_OLD_OK);
    CHECK(test, lbcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, lbcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (lbcase_lookup){bundle, base, &room};
    CHECK(test, lbcase_bundle_find(&lookup, case_id, &golden));
    fresh = lbcase_old_block(&work);
    CHECK_EQ_U64(test, lbcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, lbcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void lbcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, lbcase_golden_of(group, &bundle));
    for (size_t index = 0; index < lbcase_case_count; index++) {
        if (strcmp(lbcase_cases[index].group, group) == 0) {
            check_case(test, &lbcase_cases[index], bundle);
        }
    }
}
