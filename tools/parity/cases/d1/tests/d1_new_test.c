#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/accepted/d1.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/d1/d1case_goldens.h"
#include "tools/parity/cases/d1/d1case_new.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512, CASES = 10 };

static d1case_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];

static casecmp_verdict compare(core_str_t case_id, const d1case_block *golden, const d1case_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    core_str_t entries = {(const char *)parity_accepted_d1, parity_accepted_d1_len};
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
    CHECK_EQ_I64(test, d1case_new_scan(&work, false), D1CASE_SCAN_CLEAN);
    CHECK_EQ_I64(test, d1case_new_scan(&work, true), D1CASE_SCAN_CLEAN);
}

static void check_case(ctest_t *test, const d1case_def *def) {
    core_str_t golden_text;
    d1case_block golden;
    d1case_block fresh;
    core_str_t case_id = case_text(&work.file, work.file.case_id);
    CHECK(test, d1case_golden_of(def->name, &golden_text));
    CHECK(test, d1case_bundle_split(golden_text, &golden));
    CHECK_EQ_I64(test, d1case_new_run(&work, def), D1CASE_NEW_OK);
    case_id = case_text(&work.file, work.file.case_id);
    fresh = d1case_new_block(&work);
    CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
    check_canaries(test);
}

static void check_named(ctest_t *test, const char *name) {
    const d1case_def *def = d1case_case_named(name);
    CHECK(test, def != NULL);
    if (def != NULL) check_case(test, def);
}

static void t_pull_cold(ctest_t *test) { check_named(test, "pull_cold"); }
static void t_push_book(ctest_t *test) { check_named(test, "push_book"); }
static void t_push_cancel(ctest_t *test) { check_named(test, "push_cancel"); }
static void t_push_failed(ctest_t *test) { check_named(test, "push_failed"); }
static void t_push_limited(ctest_t *test) { check_named(test, "push_limited"); }
static void t_push_unsure(ctest_t *test) { check_named(test, "push_unsure"); }
static void t_push_update(ctest_t *test) { check_named(test, "push_update"); }
static void t_want_restart(ctest_t *test) { check_named(test, "want_restart"); }
static void t_website_change(ctest_t *test) { check_named(test, "website_change"); }
static void t_website_missing(ctest_t *test) { check_named(test, "website_missing"); }

static void t_every_case_has_a_test(ctest_t *test) { CHECK_EQ_U64(test, d1case_case_count, CASES); }

CTEST_SUITE("d1_new",
            {"pull_cold", t_pull_cold},
            {"push_book", t_push_book},
            {"push_cancel", t_push_cancel},
            {"push_failed", t_push_failed},
            {"push_limited", t_push_limited},
            {"push_unsure", t_push_unsure},
            {"push_update", t_push_update},
            {"want_restart", t_want_restart},
            {"website_change", t_website_change},
            {"website_missing", t_website_missing},
            {"every_case_has_a_test", t_every_case_has_a_test})
