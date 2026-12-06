#include "tools/parity/cases/shifts/tests/shcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/shifts/shcase_goldens.h"
#include "tools/parity/cases/shifts/shcase_old.h"
#include "tools/parity/cases/shifts/tests/shcase_report.h"

static shcase_old_work work;
static char dump_room[SHCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const shcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    shcase_lookup lookup;
    shcase_block golden;
    shcase_block fresh;
    CHECK_EQ_I64(test, shcase_old_run(&work, def), SHCASE_OLD_OK);
    CHECK(test, shcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, shcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (shcase_lookup){bundle, base, &room};
    CHECK(test, shcase_bundle_find(&lookup, case_id, &golden));
    fresh = shcase_old_block(&work);
    CHECK_EQ_U64(test, shcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, shcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void shcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, shcase_golden_of(group, &bundle));
    for (size_t index = 0; index < shcase_case_count; index++) {
        if (strcmp(shcase_cases[index].group, group) == 0) {
            check_case(test, &shcase_cases[index], bundle);
        }
    }
}
