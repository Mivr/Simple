#include "tools/parity/cases/calendar/tests/calcase_new_check.h"

#include <stdio.h>
#include <string.h>

#include "tools/parity/case/casecmp.h"
#include "tools/parity/accepted/calendar.h"
#include "tools/parity/cases/calendar/calcase_goldens.h"
#include "tools/parity/cases/calendar/calcase_new.h"

enum { REPORT_BYTES = 1048576, ENTRY_START_BYTES = 24, WHY_BYTES = 512 };

static calcase_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];
static char settles_room[PARITY_NEW_SETTLES_BYTES];

static casecmp_verdict compare(core_str_t case_id, const calcase_block *golden, const calcase_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    casecmp_counts counts;
    core_buf_t report;
    core_buf_t why;
    core_str_t entries = {(const char *)parity_accepted_calendar, parity_accepted_calendar_len};
    casecmp_verdict verdict;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, entries, &why) != CASE_OK) {
        return CASECMP_E_ARG;
    }
    verdict = casecmp_run(&input, &accepted, &counts, &report);
    if (verdict != CASECMP_PASS) fprintf(stderr, "%s", parity_new_settles_text(&work.runner, case_id, settles_room, sizeof settles_room));
    if (verdict != CASECMP_PASS) {
        fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    }
    return verdict;
}

static bool entry_of(core_str_t line, core_str_t *entry) {
    core_str_t start = core_str_from_cstr("{\"name\":\"calendar\",\"title\"");
    size_t begin = core_str_find(line, start);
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

static core_str_t text_of(core_str_t line) {
    core_str_t rest = line;
    for (int skipped = 0; skipped < 2 && rest.len > 0; skipped++) {
        size_t space = core_str_find(rest, core_str_from_cstr(" "));
        rest = (core_str_t){rest.ptr + space + 1, rest.len - space - 1};
    }
    return rest;
}

static bool two_tools_lists_are_byte_equal(core_str_t second, core_str_t third) {
    return core_str_eq(text_of(second), text_of(third));
}

static void check_tools_list(ctest_t *test, const calcase_block *golden, const calcase_block *fresh) {
    core_str_t entry;
    core_str_t second = calcase_line_of(fresh->transcript, 3);
    core_str_t third = calcase_line_of(fresh->transcript, 4);
    CHECK(test, core_str_eq(calcase_line_of(golden->transcript, 2), calcase_line_of(fresh->transcript, 2)));
    CHECK(test, entry_of(calcase_line_of(golden->transcript, 3), &entry));
    CHECK(test, core_str_find(second, entry) != CORE_NPOS);
    CHECK(test, core_str_find(third, entry) != CORE_NPOS);
    CHECK(test, two_tools_lists_are_byte_equal(second, third));
}

static void check_case(ctest_t *test, const calcase_case_def *def, core_str_t bundle) {
    core_str_t case_id;
    calcase_block golden;
    calcase_block fresh;
    calcase_block same;
    CHECK_EQ_I64(test, calcase_new_run(&work, def), CALCASE_NEW_OK);
    CHECK(test, calcase_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, calcase_bundle_find(bundle, case_id, &golden));
    fresh = calcase_new_block(&work);
    if (def->compare == CALCASE_COMPARE_STEPS) {
        CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
        return;
    }
    check_tools_list(test, &golden, &fresh);
    same = (calcase_block){fresh.transcript, golden.dump};
    CHECK_EQ_I64(test, compare(case_id, &same, &fresh), CASECMP_PASS);
}

void calcase_new_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, calcase_golden_of(group, &bundle));
    for (size_t index = 0; index < calcase_case_count; index++) {
        if (strcmp(calcase_cases[index].group, group) == 0) {
            check_case(test, &calcase_cases[index], bundle);
        }
    }
}
