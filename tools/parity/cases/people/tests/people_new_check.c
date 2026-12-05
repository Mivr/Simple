#include "tools/parity/cases/people/tests/people_new_check.h"

#include <stdio.h>
#include <string.h>

#include "tools/parity/accepted/people.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/cases/people/people_goldens.h"
#include "tools/parity/cases/people/people_new.h"

enum { REPORT_BYTES = 65536, ENTRY_START_BYTES = 24, WHY_BYTES = 512 };

static people_new_work work;
static casecmp_accepted accepted;
static char report_room[REPORT_BYTES];
static char why_room[WHY_BYTES];

static casecmp_verdict compare(core_str_t case_id, const people_block *golden, const people_block *fresh) {
    casecmp_input input = {case_id, {golden->transcript, fresh->transcript}, {golden->dump, fresh->dump}};
    casecmp_counts counts;
    core_buf_t report;
    core_buf_t why;
    core_str_t entries = {(const char *)parity_accepted_people, parity_accepted_people_len};
    casecmp_verdict verdict;
    if (!core_buf_init(&report, report_room, sizeof report_room) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return CASECMP_E_ARG;
    }
    if (casecmp_read(&accepted, entries, &why) != CASE_OK) {
        return CASECMP_E_ARG;
    }
    verdict = casecmp_run(&input, &accepted, &counts, &report);
    if (verdict != CASECMP_PASS) {
        fprintf(stderr, "%.*s\n", (int)core_buf_len(&report), core_buf_cstr(&report));
    }
    return verdict;
}

static bool entry_of(core_str_t line, core_str_t *entry) {
    core_str_t start = core_str_from_cstr("{\"name\":\"people\",\"title\"");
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

static core_str_t after_name(core_str_t text, size_t *length) {
    core_str_t marker = core_str_from_cstr("{\"name\":\"");
    size_t found = core_str_find(text, marker);
    core_str_t rest;
    *length = 0;
    if (found == CORE_NPOS) {
        return (core_str_t){NULL, 0};
    }
    rest = (core_str_t){text.ptr + found + marker.len, text.len - found - marker.len};
    *length = core_str_find(rest, core_str_from_cstr("\""));
    return *length == CORE_NPOS ? (core_str_t){NULL, 0} : rest;
}

static bool same_tool_names(core_str_t first, core_str_t second) {
    size_t first_length = 0;
    size_t second_length = 0;
    first = after_name(first, &first_length);
    second = after_name(second, &second_length);
    while (first.ptr != NULL && second.ptr != NULL) {
        if (first_length != second_length || memcmp(first.ptr, second.ptr, first_length) != 0) {
            return false;
        }
        first = after_name(first, &first_length);
        second = after_name(second, &second_length);
    }
    return first.ptr == NULL && second.ptr == NULL;
}

static void check_tools_list(ctest_t *test, const people_block *golden, const people_block *fresh) {
    core_str_t entry;
    core_str_t second = people_line_of(fresh->transcript, 3);
    core_str_t third = people_line_of(fresh->transcript, 4);
    CHECK(test, core_str_eq(people_line_of(golden->transcript, 2), people_line_of(fresh->transcript, 2)));
    CHECK(test, entry_of(people_line_of(golden->transcript, 3), &entry));
    CHECK(test, core_str_find(second, entry) != CORE_NPOS);
    CHECK(test, core_str_find(third, entry) != CORE_NPOS);
    CHECK(test, same_tool_names(text_of(second), text_of(third)));
}

static void check_case(ctest_t *test, const people_case_def *def, core_str_t bundle) {
    core_str_t case_id;
    people_block golden;
    people_block fresh;
    people_block same;
    CHECK_EQ_I64(test, people_new_run(&work, def), PEOPLE_NEW_OK);
    CHECK(test, people_case_id(core_buf_str(&work.text), &case_id));
    CHECK(test, people_bundle_find(bundle, case_id, &golden));
    fresh = people_new_block(&work);
    if (def->compare == PEOPLE_COMPARE_STEPS) {
        CHECK_EQ_I64(test, compare(case_id, &golden, &fresh), CASECMP_PASS);
        return;
    }
    check_tools_list(test, &golden, &fresh);
    same = (people_block){fresh.transcript, golden.dump};
    CHECK_EQ_I64(test, compare(case_id, &same, &fresh), CASECMP_PASS);
}

void people_new_check_group(ctest_t *test, const char *group) {
    core_str_t bundle;
    CHECK(test, people_golden_of(group, &bundle));
    for (size_t index = 0; index < people_case_count; index++) {
        if (strcmp(people_cases[index].group, group) == 0) {
            check_case(test, &people_cases[index], bundle);
        }
    }
}
