#include "tools/parity/cases/notifications/tests/ntcase_new_check.h"

#include <stdio.h>
#include <string.h>

#include "tools/parity/accepted/notifications.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/notifications/ntcase_goldens.h"
#include "tools/parity/cases/notifications/ntcase_new.h"

enum { REPORT_BYTES = 1048576, WHY_BYTES = 512 };

static ntcase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];
static char dump_room[NTCASE_DUMP_BYTES];
static bool quiet;

static casecmp_verdict compare(core_str_t case_id, const ntcase_block *golden, const ntcase_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    casecmp_counts counts;
    core_buf_t report;
    core_buf_t why;
    core_str_t entries = {(const char *)parity_accepted_notifications, parity_accepted_notifications_len};
    casecmp_verdict verdict;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, entries, &why) != CASE_OK) {
        return CASECMP_E_ARG;
    }
    verdict = casecmp_run(&input, &accepted, &counts, &report);
    if (verdict != CASECMP_PASS) fprintf(stderr, "%s", parity_new_settles_text(&work.runner, case_id, settles_room, sizeof settles_room));
    if (verdict != CASECMP_PASS && !quiet) {
        fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    }
    return verdict;
}

static bool entry_of(core_str_t line, core_str_t *entry) {
    size_t begin = core_str_find(line, core_str_from_cstr("{\"name\":\"notifications\",\"title\""));
    core_str_t rest;
    size_t next;
    if (begin == CORE_NPOS) {
        return false;
    }
    rest = (core_str_t){line.ptr + begin + 1, line.len - begin - 1};
    next = core_str_find(rest, core_str_from_cstr(",{\"name\":\""));
    *entry = (core_str_t){line.ptr + begin, next == CORE_NPOS ? line.len - begin : next + 1};
    return true;
}

static void check_step(ctest_t *test, core_str_t old_line, core_str_t new_line) {
    core_str_t entry;
    bool listing = core_str_find(old_line, core_str_from_cstr("\"tools\":[")) != CORE_NPOS;
    if (!listing) {
        CHECK(test, core_str_eq(old_line, new_line));
        return;
    }
    CHECK(test, entry_of(old_line, &entry));
    CHECK(test, core_str_find(new_line, entry) != CORE_NPOS);
}

static void check_tools_list(ctest_t *test, const ntcase_block *golden, const ntcase_block *fresh, core_str_t case_id) {
    size_t steps = 0;
    ntcase_block same = {fresh->transcript, golden->dump};
    while (ntcase_line_of(golden->transcript, steps + 2).len > 0) {
        steps++;
    }
    CHECK(test, steps > 0);
    for (size_t step = 0; step < steps; step++) {
        check_step(test, ntcase_line_of(golden->transcript, step + 2), ntcase_line_of(fresh->transcript, step + 2));
    }
    CHECK_EQ_I64(test, compare(case_id, &same, fresh), CASECMP_PASS);
}

static bool run_case(const ntcase_def *def, core_str_t bundle, core_str_t *case_id, ntcase_block *golden) {
    core_str_t base;
    core_buf_t room;
    ntcase_lookup lookup;
    if (ntcase_new_run(&work, def) != NTCASE_NEW_OK || !ntcase_case_id(core_buf_str(&work.text), case_id)) {
        return false;
    }
    if (!ntcase_seed_base(def->seed, &base) || !core_buf_init(&room, dump_room, sizeof dump_room)) {
        return false;
    }
    lookup = (ntcase_lookup){bundle, base, &room};
    return ntcase_bundle_find(&lookup, *case_id, golden);
}

static void check_case(ctest_t *test, const ntcase_def *def, core_str_t bundle) {
    core_str_t case_id;
    ntcase_block golden;
    ntcase_block fresh;
    CHECK(test, run_case(def, bundle, &case_id, &golden));
    fresh = ntcase_new_block(&work);
    if (def->compare == NTCASE_COMPARE_STEPS) {
        CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
    } else {
        check_tools_list(test, &golden, &fresh, case_id);
    }
}

void ntcase_new_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, ntcase_golden_of(group, &bundle));
    for (size_t index = 0; index < ntcase_case_count; index++) {
        if (strcmp(ntcase_cases[index].group, group) == 0) {
            check_case(test, &ntcase_cases[index], bundle);
        }
    }
}

static size_t count_of(core_str_t text, const char *word) {
    size_t count = 0;
    core_str_t rest = text;
    size_t found = core_str_find(rest, core_str_from_cstr(word));
    while (found != CORE_NPOS) {
        count++;
        rest = (core_str_t){rest.ptr + found + 1u, rest.len - found - 1u};
        found = core_str_find(rest, core_str_from_cstr(word));
    }
    return count;
}

static bool step_line(const char *old_line) {
    return strncmp(old_line, "old: ", 5) == 0 && old_line[5] >= '0' && old_line[5] <= '9';
}

static size_t expected_steps(const ntcase_held *held) {
    size_t steps = 0;
    for (size_t index = 0; index < held->count; index++) {
        if (step_line(held->lines[index].old_line)) steps++;
    }
    return steps;
}

void ntcase_new_check_held(ctest_t *test, const ntcase_held *held) {
    core_str_t bundle;
    core_str_t report = {report_room, 0};
    quiet = true;
    CHECK(test, ntcase_golden_of(held->group, &bundle));
    for (size_t index = 0; index < ntcase_case_count; index++) {
        core_str_t case_id;
        ntcase_block golden;
        ntcase_block fresh;
        if (strcmp(ntcase_cases[index].group, held->group) != 0) continue;
        CHECK(test, run_case(&ntcase_cases[index], bundle, &case_id, &golden));
        fresh = ntcase_new_block(&work);
        CHECK(test, compare(case_id, &golden, &fresh) != CASECMP_PASS);
    }
    quiet = false;
    report.len = strlen(report_room);
    CHECK_EQ_U64(test, count_of(report, "differs"), held->count);
    CHECK_EQ_U64(test, count_of(report, "step "), expected_steps(held));
    for (size_t index = 0; index < held->count; index++) {
        CHECK(test, core_str_find(report, core_str_from_cstr(held->lines[index].old_line)) != CORE_NPOS);
        CHECK(test, core_str_find(report, core_str_from_cstr(held->lines[index].new_line)) != CORE_NPOS);
    }
}
