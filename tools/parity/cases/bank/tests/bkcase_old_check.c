#include "tools/parity/cases/bank/tests/bkcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/bank/bkcase_goldens.h"
#include "tools/parity/cases/bank/bkcase_old.h"
#include "tools/parity/cases/bank/tests/bkcase_report.h"

static bkcase_old_work work;
static char dump_room[BKCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const bkcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    bkcase_lookup lookup;
    bkcase_block golden;
    bkcase_block fresh;
    CHECK_EQ_I64(test, bkcase_old_run(&work, def), BKCASE_OLD_OK);
    CHECK(test, bkcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, bkcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (bkcase_lookup){bundle, base, &room};
    CHECK(test, bkcase_bundle_find(&lookup, case_id, &golden));
    fresh = bkcase_old_block(&work);
    CHECK_EQ_U64(test, bkcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, bkcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void bkcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, bkcase_golden_of(group, &bundle));
    for (size_t index = 0; index < bkcase_case_count; index++) {
        if (strcmp(bkcase_cases[index].group, group) == 0) {
            check_case(test, &bkcase_cases[index], bundle);
        }
    }
}
