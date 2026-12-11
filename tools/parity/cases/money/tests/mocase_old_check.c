#include "tools/parity/cases/money/tests/mocase_old_check.h"

#include <string.h>

#include "tools/parity/cases/money/mocase_goldens.h"
#include "tools/parity/cases/money/mocase_old.h"
#include "tools/parity/cases/money/tests/mocase_report.h"

static mocase_old_work work;
static char dump_room[MOCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const mocase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    mocase_lookup lookup;
    mocase_block golden;
    mocase_block fresh;
    CHECK_EQ_I64(test, mocase_old_run(&work, def), MOCASE_OLD_OK);
    CHECK(test, mocase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, mocase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (mocase_lookup){bundle, base, &room};
    CHECK(test, mocase_bundle_find(&lookup, case_id, &golden));
    fresh = mocase_old_block(&work);
    CHECK_EQ_U64(test, mocase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, mocase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void mocase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, mocase_golden_of(group, &bundle));
    for (size_t index = 0; index < mocase_case_count; index++) {
        if (strcmp(mocase_cases[index].group, group) == 0) {
            check_case(test, &mocase_cases[index], bundle);
        }
    }
}
