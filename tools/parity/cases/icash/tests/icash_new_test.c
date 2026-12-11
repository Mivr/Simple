#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/accepted/icash.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/icash/iccase_goldens.h"
#include "tools/parity/cases/icash/iccase_new.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512 };

static iccase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];

static casecmp_verdict compare(core_str_t case_id, const iccase_block *golden, const iccase_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    core_str_t entries = {(const char *)parity_accepted_icash, parity_accepted_icash_len};
    casecmp_counts counts;
    core_buf_t report;
    core_buf_t why;
    casecmp_verdict verdict;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, entries, &why) != CASE_OK) return CASECMP_E_ARG;
    verdict = casecmp_run(&input, &accepted, &counts, &report);
    if (verdict != CASECMP_PASS) fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    return verdict;
}

static void check_canaries(ctest_t *test) {
    CHECK(test, parity_outside_canary_in(core_buf_str(&work.exchanges), work.setup.services, PARITY_OUTSIDE_BYTES,
                                         NULL));
    CHECK_EQ_I64(test, iccase_new_scan(&work, false), ICCASE_SCAN_CLEAN);
    CHECK_EQ_I64(test, iccase_new_scan(&work, true), ICCASE_SCAN_CLEAN);
}

static void check_case(ctest_t *test, const iccase_def *def) {
    core_str_t golden_text;
    iccase_block golden;
    iccase_block fresh;
    core_str_t case_id = case_text(&work.file, work.file.case_id);
    CHECK(test, iccase_golden_of(def->name, &golden_text));
    CHECK(test, iccase_bundle_split(golden_text, &golden));
    CHECK_EQ_I64(test, iccase_new_run(&work, def), ICCASE_NEW_OK);
    case_id = case_text(&work.file, work.file.case_id);
    fresh = iccase_new_block(&work);
    CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
    check_canaries(test);
}

static void t_every_case_answers_as_the_old_app(ctest_t *test) {
    for (size_t index = 0; index < iccase_case_count; index++) check_case(test, &iccase_cases[index]);
}

CTEST_SUITE("icash_new", {"every_case_answers_as_the_old_app", t_every_case_answers_as_the_old_app})
