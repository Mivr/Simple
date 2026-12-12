#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/accepted/viva.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/viva/vvcase_goldens.h"
#include "tools/parity/cases/viva/vvcase_new.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512, CREDENTIAL_BYTES = 8192, CASES = 7 };

static vvcase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];
static char credential_room[CREDENTIAL_BYTES];

static casecmp_verdict compare(core_str_t case_id, const vvcase_block *golden, const vvcase_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    core_str_t entries = {(const char *)parity_accepted_viva, parity_accepted_viva_len};
    casecmp_counts counts;
    core_buf_t report;
    core_buf_t why;
    casecmp_verdict verdict;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, entries, &why) != CASE_OK) return CASECMP_E_ARG;
    verdict = casecmp_run(&input, &accepted, &counts, &report);
    if (verdict != CASECMP_PASS) fprintf(stderr, "%s", parity_new_settles_text(&work.runner, case_id, settles_room, sizeof settles_room));
    if (verdict != CASECMP_PASS) fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    return verdict;
}

static void check_canaries(ctest_t *test) {
    core_buf_t credentials;
    CHECK(test, core_buf_init(&credentials, credential_room, sizeof credential_room));
    CHECK(test, parity_outside_credentials(&credentials, &work.setup, PARITY_OUTSIDE_NEW_FORM));
    CHECK(test, parity_outside_canary_in(core_buf_str(&credentials), work.setup.services, PARITY_OUTSIDE_BYTES, NULL));
    CHECK(test, !parity_outside_canary_in(core_buf_str(&work.exchanges), work.setup.services, PARITY_OUTSIDE_BYTES,
                                          NULL));
    CHECK_EQ_I64(test, vvcase_new_scan(&work, false), VVCASE_SCAN_CLEAN);
    CHECK_EQ_I64(test, vvcase_new_scan(&work, true), VVCASE_SCAN_CLEAN);
}

static void check_case(ctest_t *test, const vvcase_def *def) {
    core_str_t golden_text;
    vvcase_block golden;
    vvcase_block fresh;
    core_str_t case_id = case_text(&work.file, work.file.case_id);
    CHECK(test, vvcase_golden_of(def->name, &golden_text));
    CHECK(test, vvcase_bundle_split(golden_text, &golden));
    CHECK_EQ_I64(test, vvcase_new_run(&work, def), VVCASE_NEW_OK);
    case_id = case_text(&work.file, work.file.case_id);
    fresh = vvcase_new_block(&work);
    CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
    check_canaries(test);
}

static void check_named(ctest_t *test, const char *name) {
    const vvcase_def *def = vvcase_case_named(name);
    CHECK(test, def != NULL);
    if (def != NULL) check_case(test, def);
}

static void t_limited(ctest_t *test) { check_named(test, "limited"); }
static void t_pull_cold(ctest_t *test) { check_named(test, "pull_cold"); }
static void t_refused(ctest_t *test) { check_named(test, "refused"); }
static void t_restart_want(ctest_t *test) { check_named(test, "restart_want"); }
static void t_sales_next(ctest_t *test) { check_named(test, "sales_next"); }
static void t_token_again(ctest_t *test) { check_named(test, "token_again"); }
static void t_token_restart(ctest_t *test) { check_named(test, "token_restart"); }

static void t_every_case_has_a_test(ctest_t *test) { CHECK_EQ_U64(test, vvcase_case_count, CASES); }

CTEST_SUITE("viva_new",
            {"limited", t_limited},
            {"pull_cold", t_pull_cold},
            {"refused", t_refused},
            {"restart_want", t_restart_want},
            {"sales_next", t_sales_next},
            {"token_again", t_token_again},
            {"token_restart", t_token_restart},
            {"every_case_has_a_test", t_every_case_has_a_test})
