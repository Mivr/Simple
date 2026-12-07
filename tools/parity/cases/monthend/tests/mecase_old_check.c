#include "tools/parity/cases/monthend/tests/mecase_old_check.h"

#include <string.h>

#include "tools/parity/cases/monthend/mecase_goldens.h"
#include "tools/parity/cases/monthend/mecase_old.h"
#include "tools/parity/cases/monthend/tests/mecase_report.h"

static mecase_old_work work;
static char dump_room[MECASE_DUMP_BYTES];

static void check_case(ctest_t *test, const mecase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    mecase_lookup lookup;
    mecase_block golden;
    mecase_block fresh;
    CHECK_EQ_I64(test, mecase_old_run(&work, def), MECASE_OLD_OK);
    CHECK(test, mecase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, mecase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (mecase_lookup){bundle, base, &room};
    CHECK(test, mecase_bundle_find(&lookup, case_id, &golden));
    fresh = mecase_old_block(&work);
    CHECK_EQ_U64(test, mecase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, mecase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void mecase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, mecase_golden_of(group, &bundle));
    for (size_t index = 0; index < mecase_case_count; index++) {
        if (strcmp(mecase_cases[index].group, group) == 0) {
            check_case(test, &mecase_cases[index], bundle);
        }
    }
}
