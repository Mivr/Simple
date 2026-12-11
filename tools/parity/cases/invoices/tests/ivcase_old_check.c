#include "tools/parity/cases/invoices/tests/ivcase_old_check.h"

#include <string.h>

#include "tools/parity/cases/invoices/ivcase_goldens.h"
#include "tools/parity/cases/invoices/ivcase_old.h"
#include "tools/parity/cases/invoices/tests/ivcase_report.h"

static ivcase_old_work work;
static char dump_room[IVCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const ivcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    ivcase_lookup lookup;
    ivcase_block golden;
    ivcase_block fresh;
    CHECK_EQ_I64(test, ivcase_old_run(&work, def), IVCASE_OLD_OK);
    CHECK(test, ivcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, ivcase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (ivcase_lookup){bundle, base, &room};
    CHECK(test, ivcase_bundle_find(&lookup, case_id, &golden));
    fresh = ivcase_old_block(&work);
    CHECK_EQ_U64(test, ivcase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, ivcase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void ivcase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, ivcase_golden_of(group, &bundle));
    for (size_t index = 0; index < ivcase_case_count; index++) {
        if (strcmp(ivcase_cases[index].group, group) == 0) {
            check_case(test, &ivcase_cases[index], bundle);
        }
    }
}
