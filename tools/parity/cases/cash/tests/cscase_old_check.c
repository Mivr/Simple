#include "tools/parity/cases/cash/tests/cscase_old_check.h"

#include <string.h>

#include "tools/parity/cases/cash/cscase_goldens.h"
#include "tools/parity/cases/cash/cscase_old.h"
#include "tools/parity/cases/cash/tests/cscase_report.h"

static cscase_old_work work;
static char dump_room[CSCASE_DUMP_BYTES];

static void check_case(ctest_t *test, const cscase_def *def, core_str_t bundle) {
    core_str_t case_id;
    core_str_t base;
    core_buf_t room;
    cscase_lookup lookup;
    cscase_block golden;
    cscase_block fresh;
    CHECK_EQ_I64(test, cscase_old_run(&work, def), CSCASE_OLD_OK);
    CHECK(test, cscase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, cscase_seed_base(def->seed, &base));
    CHECK(test, core_buf_init(&room, dump_room, sizeof dump_room));
    lookup = (cscase_lookup){bundle, base, &room};
    CHECK(test, cscase_bundle_find(&lookup, case_id, &golden));
    fresh = cscase_old_block(&work);
    CHECK_EQ_U64(test, cscase_report_difference("transcript", golden.transcript, fresh.transcript), 0);
    CHECK_EQ_U64(test, cscase_report_difference("dump", golden.dump, fresh.dump), 0);
    CHECK(test, fresh.transcript.len > 0);
}

void cscase_old_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, cscase_golden_of(group, &bundle));
    for (size_t index = 0; index < cscase_case_count; index++) {
        if (strcmp(cscase_cases[index].group, group) == 0) {
            check_case(test, &cscase_cases[index], bundle);
        }
    }
}
