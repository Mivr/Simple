#include "tools/parity/cases/notifications/tests/ntcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/notifications/ntcase_goldens.h"
#include "tools/parity/cases/notifications/ntcase_old.h"
#include "tools/parity/cases/notifications/tests/ntcase_report.h"

static ntcase_old_work work;
static char dump_room[NTCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const ntcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    ntcase_lookup lookup;
    ntcase_block golden;
    ntcase_block fresh;
    CHECK_EQ_I64(test, ntcase_old_run(&work, def), NTCASE_OLD_OK);
    CHECK(test, ntcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, ntcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (ntcase_lookup){bundle, base, &room};
    CHECK(test, ntcase_bundle_find(&lookup, case_id, &golden));
    fresh = ntcase_old_block(&work);
    CHECK_EQ_U64(test, ntcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, ntcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void ntcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, ntcase_golden_of(group, &bundle));
    for (size_t index = 0; index < ntcase_case_count; index++) {
        if (strcmp(ntcase_cases[index].group, group) == 0) {
            check_case(test, &ntcase_cases[index], bundle);
        }
    }
}
