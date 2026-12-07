#include "tools/parity/cases/pos/tests/pscase_old_check.h"

#include <string.h>

#include "tools/parity/cases/pos/pscase_goldens.h"
#include "tools/parity/cases/pos/pscase_old.h"
#include "tools/parity/cases/pos/tests/pscase_report.h"

static pscase_old_work work;
static char dump_room[PSCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const pscase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    pscase_lookup lookup;
    pscase_block golden;
    pscase_block fresh;
    CHECK_EQ_I64(test, pscase_old_run(&work, def), PSCASE_OLD_OK);
    CHECK(test, pscase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, pscase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (pscase_lookup){bundle, base, &room};
    CHECK(test, pscase_bundle_find(&lookup, case_id, &golden));
    fresh = pscase_old_block(&work);
    CHECK_EQ_U64(test, pscase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, pscase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void pscase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, pscase_golden_of(group, &bundle));
    for (size_t index = 0; index < pscase_case_count; index++) {
        if (strcmp(pscase_cases[index].group, group) == 0) {
            check_case(test, &pscase_cases[index], bundle);
        }
    }
}
