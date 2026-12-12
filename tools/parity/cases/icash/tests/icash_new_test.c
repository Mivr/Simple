#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/accepted/icash.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/icash/iccase_goldens.h"
#include "tools/parity/cases/icash/iccase_new.h"
#include "tools/parity/cases/icash/iccase_windows.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512, CASES = 11 };

static iccase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];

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
    if (verdict != CASECMP_PASS) fprintf(stderr, "%s", parity_new_settles_text(&work.runner, case_id, settles_room, sizeof settles_room));
    if (verdict != CASECMP_PASS) fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    return verdict;
}

static void check_canaries(ctest_t *test) {
    CHECK(test, parity_outside_canary_in(core_buf_str(&work.exchanges), work.setup.services, PARITY_OUTSIDE_BYTES,
                                         NULL));
    CHECK_EQ_I64(test, iccase_new_scan(&work, false), ICCASE_SCAN_CLEAN);
    CHECK_EQ_I64(test, iccase_new_scan(&work, true), ICCASE_SCAN_CLEAN);
}

static void check_windows(ctest_t *test) {
    iccase_windows windows;
    iccase_windows_check(core_buf_str(&work.exchanges), &windows);
    CHECK_EQ_U64(test, windows.gaps, 0);
    CHECK_EQ_U64(test, windows.unread, 0);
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
    check_windows(test);
}

static void check_named(ctest_t *test, const char *name) {
    const iccase_def *def = iccase_case_named(name);
    CHECK(test, def != NULL);
    if (def != NULL) check_case(test, def);
}

static void t_pull_menu(ctest_t *test) { check_named(test, "pull_menu"); }
static void t_push_add(ctest_t *test) { check_named(test, "push_add"); }
static void t_push_refused(ctest_t *test) { check_named(test, "push_refused"); }
static void t_push_add_restart(ctest_t *test) { check_named(test, "push_add_restart"); }
static void t_push_add_unknown(ctest_t *test) { check_named(test, "push_add_unknown"); }
static void t_session_expired(ctest_t *test) { check_named(test, "session_expired"); }
static void t_limited(ctest_t *test) { check_named(test, "limited"); }
static void t_restart_want(ctest_t *test) { check_named(test, "restart_want"); }
static void t_login_retries(ctest_t *test) { check_named(test, "login_retries"); }
static void t_receipt_in_the_drift(ctest_t *test) { check_named(test, "receipt_in_the_drift"); }
static void t_push_add_landed(ctest_t *test) { check_named(test, "push_add_landed"); }

static void t_every_case_has_a_test(ctest_t *test) { CHECK_EQ_U64(test, iccase_case_count, CASES); }

CTEST_SUITE("icash_new", {"pull_menu", t_pull_menu}, {"push_add", t_push_add}, {"push_refused", t_push_refused},
            {"push_add_restart", t_push_add_restart}, {"push_add_unknown", t_push_add_unknown},
            {"session_expired", t_session_expired}, {"limited", t_limited}, {"restart_want", t_restart_want},
            {"login_retries", t_login_retries}, {"receipt_in_the_drift", t_receipt_in_the_drift}, {"push_add_landed", t_push_add_landed},
            {"every_case_has_a_test", t_every_case_has_a_test})
