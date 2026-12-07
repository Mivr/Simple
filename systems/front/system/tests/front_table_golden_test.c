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

enum { CALENDAR_FAMILY = 0, PEOPLE_FAMILY = 1, SYNC_FAMILY = 2, FEEDBACK_FAMILY = 3, MONEY_FAMILY = 4, POS_FAMILY = 5,
       RESERVATIONS_FAMILY = 6, SHIFTS_FAMILY = 7, CASH_FAMILY = 8, NOTIFICATIONS_FAMILY = 9, BANK_FAMILY = 10,
       INVOICES_FAMILY = 11, BOOKS_FAMILY = 12, MONTHEND_FAMILY = 13, LABOUR_FAMILY = 14 };

enum { CALENDAR_FIRST = 0, PEOPLE_FIRST = 3, SYNC_FIRST = 7, FEEDBACK_FIRST = 9, MONEY_FIRST = 17, POS_FIRST = 20,
       RESERVATIONS_FIRST = 30, SHIFTS_FIRST = 36, CASH_FIRST = 46, NOTIFICATIONS_FIRST = 54, BANK_FIRST = 56,
       INVOICES_FIRST = 62, BOOKS_FIRST = 71, MONTHEND_FIRST = 81, LABOUR_FIRST = 92 };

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

static void t_notifications_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_notifications(), NOTIFICATIONS_FAMILY);
    check_actions(test, golden_notifications(), NOTIFICATIONS_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_notifications(), "action.name"), 2);
}

static void t_the_notification_tool_rows_equal_golden(ctest_t *test) {
    for (uint16_t index = 0; index < FRONT_TOOLS; index++) {
        const declare_tool *row = &front_tools[index];
        uint32_t flags = 0;
        CHECK(test, golden_equals(golden_notifications(), "tool.name", index, row->name));
        CHECK(test, golden_equals(golden_notifications(), "tool.title", index, row->title));
        CHECK(test, golden_equals(golden_notifications(), "tool.description", index, row->description));
        CHECK(test, golden_equals(golden_notifications(), "tool.schema", index, row->schema));
        CHECK(test, golden_number(golden_notifications(), "tool.flags", index, &flags));
        CHECK_EQ_U64(test, flags, row->annotations);
    }
    CHECK_EQ_U64(test, golden_count(golden_notifications(), "tool.name"), FRONT_TOOLS);
}

static void t_labour_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_labour(), LABOUR_FAMILY);
    check_actions(test, golden_labour(), LABOUR_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_labour(), "action.name"), 7);
}

static void t_sync_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_sync(), SYNC_FAMILY);
    check_actions(test, golden_sync(), SYNC_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_sync(), "action.name"), 2);
}

static void t_money_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_money(), MONEY_FAMILY);
    check_actions(test, golden_money(), MONEY_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_money(), "action.name"), 3);
}

static void t_pos_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_pos(), POS_FAMILY);
    check_actions(test, golden_pos(), POS_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_pos(), "action.name"), 10);
}

static void t_cash_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_cash(), CASH_FAMILY);
    check_actions(test, golden_cash(), CASH_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_cash(), "action.name"), 8);
}

static void t_bank_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_bank(), BANK_FAMILY);
    check_actions(test, golden_bank(), BANK_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_bank(), "action.name"), 6);
}

static void t_invoices_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_invoices(), INVOICES_FAMILY);
    check_actions(test, golden_invoices(), INVOICES_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_invoices(), "action.name"), 9);
}

static void t_books_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_books(), BOOKS_FAMILY);
    check_actions(test, golden_books(), BOOKS_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_books(), "action.name"), 10);
}

static void t_monthend_rows_equal_golden(ctest_t *test) {
    check_family(test, golden_monthend(), MONTHEND_FAMILY);
    check_actions(test, golden_monthend(), MONTHEND_FIRST);
    CHECK_EQ_U64(test, golden_count(golden_monthend(), "action.name"), 11);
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
           golden_count(golden_shifts(), "action.name") + golden_count(golden_labour(), "action.name") +
           golden_count(golden_notifications(), "action.name") + golden_count(golden_money(), "action.name") +
           golden_count(golden_pos(), "action.name") + golden_count(golden_cash(), "action.name") +
           golden_count(golden_bank(), "action.name") + golden_count(golden_invoices(), "action.name") +
           golden_count(golden_books(), "action.name") + golden_count(golden_monthend(), "action.name") +
           golden_count(golden_sync(), "action.name");
}

static void t_every_declared_row_is_in_the_golden_files(ctest_t *test) {
    CHECK_EQ_U64(test, front_table.action_count, golden_actions());
    CHECK_EQ_U64(test, front_table.family_count, 15);
    CHECK_EQ_U64(test, front_table.action_count, 99);
    CHECK_EQ_U64(test, front_table.tool_count, FRONT_TOOLS);
    CHECK(test, front_table.tools == front_tools);
}

CTEST_SUITE("front_table_golden", {"calendar_rows_equal_golden", t_calendar_rows_equal_golden},
            {"people_rows_equal_golden", t_people_rows_equal_golden},
            {"feedback_rows_equal_golden", t_feedback_rows_equal_golden},
            {"reservations_rows_equal_golden", t_reservations_rows_equal_golden},
            {"shifts_rows_equal_golden", t_shifts_rows_equal_golden},
            {"notifications_rows_equal_golden", t_notifications_rows_equal_golden},
            {"the_notification_tool_rows_equal_golden", t_the_notification_tool_rows_equal_golden},
            {"labour_rows_equal_golden", t_labour_rows_equal_golden},
            {"money_rows_equal_golden", t_money_rows_equal_golden},
            {"cash_rows_equal_golden", t_cash_rows_equal_golden},
            {"pos_rows_equal_golden", t_pos_rows_equal_golden},
            {"bank_rows_equal_golden", t_bank_rows_equal_golden},
            {"invoices_rows_equal_golden", t_invoices_rows_equal_golden},
            {"books_rows_equal_golden", t_books_rows_equal_golden},
            {"monthend_rows_equal_golden", t_monthend_rows_equal_golden},
            {"sync_rows_equal_golden", t_sync_rows_equal_golden},
            {"server_row_equals_golden", t_server_row_equals_golden},
            {"every_declared_row_is_in_the_golden_files", t_every_declared_row_is_in_the_golden_files})
