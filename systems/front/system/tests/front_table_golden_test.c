#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"
#include "systems/front/system/tests/golden_rows.h"

static void check_family(ctest_t *test, golden_file file, uint16_t family) {
    uint32_t order = 0;
    const declare_family *row = &front_table.families[family];
    CHECK_EQ_U64(test, golden_count(file, "family.name"), 1);
    CHECK(test, golden_equals(file, "family.name", 0, row->name));
    CHECK(test, golden_equals(file, "family.title", 0, row->title));
    CHECK(test, golden_equals(file, "family.summary", 0, row->summary));
    CHECK(test, golden_number(file, "family.order", 0, &order));
    CHECK_EQ_U64(test, order, row->order);
}

static void check_actions(ctest_t *test, golden_file file, uint16_t first) {
    size_t count = golden_count(file, "action.name");
    for (size_t index = 0; index < count; index++) {
        const declare_action *row = &front_table.actions[first + index];
        CHECK(test, golden_equals(file, "action.family", index, row->family));
        CHECK(test, golden_equals(file, "action.name", index, row->name));
        CHECK(test, golden_equals(file, "action.summary", index, row->summary));
        CHECK(test, golden_equals(file, "action.tool", index, row->tool));
    }
}

enum { CALENDAR_FAMILY = 0, PEOPLE_FAMILY = 1, FEEDBACK_FAMILY = 2, RESERVATIONS_FAMILY = 3, SHIFTS_FAMILY = 4,
       LABOUR_FAMILY = 5 };

enum { CALENDAR_FIRST = 0, PEOPLE_FIRST = 3, FEEDBACK_FIRST = 7, RESERVATIONS_FIRST = 15, SHIFTS_FIRST = 21,
       LABOUR_FIRST = 31 };

static void t_calendar_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_calendar(), CALENDAR_FAMILY);
    check_actions(test, golden_calendar(), CALENDAR_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_calendar(), "action.name"), 3);
}

static void t_people_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_people(), PEOPLE_FAMILY);
    check_actions(test, golden_people(), PEOPLE_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_people(), "action.name"), 4);
}

static void t_feedback_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_feedback(), FEEDBACK_FAMILY);
    check_actions(test, golden_feedback(), FEEDBACK_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_feedback(), "action.name"), 8);
}

static void t_reservations_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_reservations(), RESERVATIONS_FAMILY);
    check_actions(test, golden_reservations(), RESERVATIONS_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_reservations(), "action.name"), 6);
}

static void t_shifts_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_shifts(), SHIFTS_FAMILY);
    check_actions(test, golden_shifts(), SHIFTS_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_shifts(), "action.name"), 10);
}

static void t_labour_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_labour(), LABOUR_FAMILY);
    check_actions(test, golden_labour(), LABOUR_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_labour(), "action.name"), 7);
}

static void t_server_row_equals_golden(ctest_t *test) {
    const declare_server *row = front_table.server;
    CHECK(test, row != NULL);
    CHECK(test, golden_equals(golden_server(), "server.name", 0, row->name));
    CHECK(test, golden_equals(golden_server(), "server.version", 0, row->version));
    CHECK(test, golden_equals(golden_server(), "server.instructions", 0, row->instructions));
    CHECK_EQ_U64(test, row->has_directory, 1);
}

static size_t golden_actions(void) {
    return golden_count(golden_calendar(), "action.name") + golden_count(golden_people(), "action.name") +
           golden_count(golden_feedback(), "action.name") + golden_count(golden_reservations(), "action.name") +
           golden_count(golden_shifts(), "action.name") + golden_count(golden_labour(), "action.name");
}

static void t_every_declared_row_is_in_the_golden_files(ctest_t *test) {
    CHECK_EQ_U64(test, front_table.action_count, golden_actions());
    CHECK_EQ_U64(test, front_table.family_count, 6);
    CHECK_EQ_U64(test, front_table.tool_count, 0);
    CHECK(test, front_table.tools == NULL);
}

CTEST_SUITE("front_table_golden", {"calendar_rows_equal_golden", t_calendar_rows_equal_golden},
            {"people_rows_equal_golden", t_people_rows_equal_golden},
            {"feedback_rows_equal_golden", t_feedback_rows_equal_golden},
            {"reservations_rows_equal_golden", t_reservations_rows_equal_golden},
            {"shifts_rows_equal_golden", t_shifts_rows_equal_golden},
            {"labour_rows_equal_golden", t_labour_rows_equal_golden},
            {"server_row_equals_golden", t_server_row_equals_golden},
            {"every_declared_row_is_in_the_golden_files", t_every_declared_row_is_in_the_golden_files})
