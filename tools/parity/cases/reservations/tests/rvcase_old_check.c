#include "tools/parity/cases/reservations/tests/rvcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/reservations/rvcase_goldens.h"
#include "tools/parity/cases/reservations/rvcase_old.h"
#include "tools/parity/cases/reservations/tests/rvcase_report.h"

static rvcase_old_work work;
static char dump_room[RVCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const rvcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    rvcase_lookup lookup;
    rvcase_block golden;
    rvcase_block fresh;
    CHECK_EQ_I64(test, rvcase_old_run(&work, def), RVCASE_OLD_OK);
    CHECK(test, rvcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, rvcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (rvcase_lookup){bundle, base, &room};
    CHECK(test, rvcase_bundle_find(&lookup, case_id, &golden));
    fresh = rvcase_old_block(&work);
    CHECK_EQ_U64(test, rvcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, rvcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void rvcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, rvcase_golden_of(group, &bundle));
    for (size_t index = 0; index < rvcase_case_count; index++) {
        if (strcmp(rvcase_cases[index].group, group) == 0) {
            check_case(test, &rvcase_cases[index], bundle);
        }
    }
}
