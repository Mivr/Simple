#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

typedef struct table_row {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reason;
    uint8_t include_removed;
    uint32_t person;
    const char *tail;
    const char *text;
    bool is_error;
} table_row;

static const char *const ana_line = "person 1: Ana Example; email ana@example.com; active\n";
static const char *const old_line = "person 2: Old Example; email old@example.com; removed\n";

static const table_row table_rows[] = {
    {PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_CHANGED, 0, 0, 2, "", "Removed.\nperson 2: Old Example; email old@example.com; removed\n", false},
    {PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_UNCHANGED, 0, 0, 2, "",
     "Already removed.\nperson 2: Old Example; email old@example.com; removed\n", false},
    {PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_REFUSED, PEOPLE_REJECT_NO_PERSON, 0, 3, "", "Refused: there is no person 3.\n", true},
    {PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "person is required", "person is required", true},
    {PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "person must be an integer from 1 to 4294967295",
     "person must be an integer from 1 to 4294967295", true},
    {PEOPLE_TOOL_REMOVE, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "unknown argument; the argument is person",
     "unknown argument; the argument is person", true},
    {PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0, 0, 0, "", "Active people: 1.\nperson 1: Ana Example; email ana@example.com; active\n", false},
    {PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0, 1, 0, "",
     "People: 2 (1 active, 1 removed).\nperson 1: Ana Example; email ana@example.com; active\n"
     "person 2: Old Example; email old@example.com; removed\n", false},
    {PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "include_removed must be true or false",
     "include_removed must be true or false", true},
    {PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_BAD_ARGUMENTS, 0, 0, 0, "unknown argument; the argument is include_removed",
     "unknown argument; the argument is include_removed", true},
};

static bool row_renders(const table_row *row) {
    people_answered answered = people_view_bench_answered(row->tool, row->outcome, row->person);
    view_bench_reply reply = {.is_error = row->is_error, .text = row->text};
    answered.reason = row->reason;
    answered.include_removed = row->include_removed;
    return view_bench_reply_is(&answered, row->tail, &reply);
}

static void t_every_row_of_5_3s_table_renders_its_text(ctest_t *test) {
    CHECK(test, view_bench_seed_pair());
    for (uint32_t index = 0; index < sizeof table_rows / sizeof table_rows[0]; index++) {
        CHECK(test, row_renders(&table_rows[index]));
    }
}

static void t_the_person_lines_of_the_table_are_these(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    core_str_t text;
    bool is_error = true;
    answered.include_removed = 1;
    CHECK(test, view_bench_seed_pair());
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error));
    CHECK(test, strstr(text.ptr, ana_line) != NULL);
    CHECK(test, strstr(text.ptr, old_line) != NULL);
    CHECK(test, !is_error);
}

CTEST_SUITE("people_view_table",
            {"every_row_of_5_3s_table_renders_its_text", t_every_row_of_5_3s_table_renders_its_text},
            {"the_person_lines_of_the_table_are_these", t_the_person_lines_of_the_table_are_these})
