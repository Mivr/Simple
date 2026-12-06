#include "tools/parity/cases/feedback/tests/fbcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/feedback/fbcase_goldens.h"
#include "tools/parity/cases/feedback/fbcase_old.h"
#include "tools/parity/cases/feedback/tests/fbcase_report.h"

static fbcase_old_work work;
static char dump_room[FBCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const fbcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    fbcase_lookup lookup;
    fbcase_block golden;
    fbcase_block fresh;
    CHECK_EQ_I64(test, fbcase_old_run(&work, def), FBCASE_OLD_OK);
    CHECK(test, fbcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, fbcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (fbcase_lookup){bundle, base, &room};
    CHECK(test, fbcase_bundle_find(&lookup, case_id, &golden));
    fresh = fbcase_old_block(&work);
    CHECK_EQ_U64(test, fbcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, fbcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void fbcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, fbcase_golden_of(group, &bundle));
    for (size_t index = 0; index < fbcase_case_count; index++) {
        if (strcmp(fbcase_cases[index].group, group) == 0) {
            check_case(test, &fbcase_cases[index], bundle);
        }
    }
}
