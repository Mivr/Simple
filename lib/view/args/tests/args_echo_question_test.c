#include "ctest/ctest.h"
#include "lib/view/args/args.h"
#include "lib/view/args/tests/kit.h"

static const char *const alert_list_names[] = {"status", "from_date", "to_date", "offset"};
static const char *const alert_mark_names[] = {"notification_id", "note"};
static const char *const bank_wallet_names[] = {"include_archived", "from_date", "to_date"};
static const char *const invoice_get_names[] = {"invoice_id", "md5"};
static const char *const invoice_unlink_names[] = {"invoice_id"};
static const char *const books_month_names[] = {"month"};
static const char *const books_account_names[] = {"account",  "label",       "kind",       "currency",
                                                  "iban",     "opened_date", "closed_date"};
static const char *const monthend_status_names[] = {"month"};
static const char *const labour_export_names[] = {"month", "part", "offset"};
static const char *const labour_role_names[] = {"position", "role"};

static const args_keys alert_list_keys = {.names = alert_list_names, .count = 4, .echo = ARGS_ECHO_QUESTION,
                                          .before = "unknown argument: ", .after = "."};
static const args_keys alert_mark_keys = {.names = alert_mark_names, .count = 2, .echo = ARGS_ECHO_QUESTION,
                                          .before = "unknown argument: ", .after = "."};
static const args_keys bank_wallet_keys = {.names = bank_wallet_names, .count = 3, .echo = ARGS_ECHO_QUESTION,
                                           .before = "unknown argument: ", .after = "."};
static const args_keys invoice_get_keys = {.names = invoice_get_names, .count = 2, .echo = ARGS_ECHO_QUESTION,
                                           .before = "unknown argument: ", .after = "."};
static const args_keys invoice_unlink_keys = {.names = invoice_unlink_names, .count = 1,
                                              .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                              .after = "."};
static const args_keys books_month_keys = {.names = books_month_names, .count = 1, .echo = ARGS_ECHO_QUESTION,
                                           .before = "unknown argument: ", .after = "."};
static const args_keys books_account_keys = {.names = books_account_names, .count = 7, .echo = ARGS_ECHO_QUESTION,
                                             .before = "unknown argument: ", .after = "."};
static const args_keys monthend_status_keys = {.names = monthend_status_names, .count = 1,
                                               .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                               .after = "."};
static const args_keys labour_export_keys = {.names = labour_export_names, .count = 3, .echo = ARGS_ECHO_QUESTION,
                                             .before = "unknown argument: ", .after = "."};
static const args_keys labour_role_keys = {.names = labour_role_names, .count = 2, .echo = ARGS_ECHO_QUESTION,
                                           .before = "unknown argument: ", .after = "."};

static void t_notifications_unknown_key_cut_and_marked(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"bogus\":1}", &alert_list_keys), "unknown argument: bogus.");
    CHECK_EQ_STR(test, kit_unknown("{\"status\":\"x\",\"action\":\"list\"}", &alert_list_keys),
                 "unknown argument: action.");
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("a", 71), "1"), &alert_list_keys),
                 kit_join(kit_join("unknown argument: ", kit_repeat("a", 64)), "."));
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_join("a", kit_repeat("\xd0\xb6", 36)), "1"), &alert_mark_keys),
                 kit_join(kit_join("unknown argument: a", kit_repeat("\xd0\xb6", 31)), "."));
    CHECK_EQ_STR(test, kit_unknown("{\"a\\nb\":1}", &alert_mark_keys), "unknown argument: a?b.");
    CHECK_EQ_STR(test, kit_unknown("{\"note\":\"\",\"action\":1}", &alert_mark_keys), "unknown argument: action.");
}

static void t_bank_unknown_key_cut_on_a_character(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"nights\":1,\"date\":5}", &bank_wallet_keys), "unknown argument: nights.");
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_join(kit_repeat("a", 63), "\xd0\x96tail"), "1"), &bank_wallet_keys),
                 kit_join(kit_join("unknown argument: ", kit_repeat("a", 63)), "."));
}

static void t_invoices_unknown_key_cut_on_a_character(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"invoice_id\":1,\"note\":\"x\"}", &invoice_unlink_keys),
                 "unknown argument: note.");
    CHECK_EQ_STR(test,
                 kit_unknown(kit_object(kit_join(kit_repeat("a", 63), "\xd0\x96\xd0\x96"), "1"), &invoice_get_keys),
                 kit_join(kit_join("unknown argument: ", kit_repeat("a", 63)), "."));
}

static void t_books_unknown_key_at_the_top(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"month\":\"2026-11\",\"bogus\":1}", &books_month_keys),
                 "unknown argument: bogus.");
    CHECK_EQ_STR(test, kit_unknown("{\"label\":\"new\",\"line\\u0007\":1}", &books_account_keys),
                 "unknown argument: line?.");
    CHECK_EQ_STR(test,
                 kit_unknown("{\"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij\xc3\xa9\xc3\xa9\":1}",
                             &books_month_keys),
                 "unknown argument: abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghij\xc3\xa9.");
}

static void t_monthend_and_labour_unknown_key(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"bogus\":1}", &monthend_status_keys), "unknown argument: bogus.");
    CHECK_EQ_STR(test, kit_unknown("{\"part\":\"hours\",\"x\":1}", &labour_export_keys), "unknown argument: x.");
    CHECK_EQ_STR(test, kit_unknown("{\"action\":\"set_role\"}", &labour_role_keys), "unknown argument: action.");
}

static void t_question_marks_control_and_delete_and_shows_empty_as_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, kit_unknown("{\"\\u0000\\u001f \\u007f~\":1}", &monthend_status_keys),
                 "unknown argument: ?? ?~.");
    CHECK_EQ_STR(test, kit_unknown("{\"\":1}", &labour_role_keys), "unknown argument: .");
    CHECK_EQ_STR(test, kit_unknown(kit_object(kit_repeat("q", 65), "1"), &invoice_get_keys),
                 kit_join(kit_join("unknown argument: ", kit_repeat("q", 64)), "."));
}

CTEST_SUITE("args_echo_question", {"notifications_unknown_key_cut_and_marked", t_notifications_unknown_key_cut_and_marked},
            {"bank_unknown_key_cut_on_a_character", t_bank_unknown_key_cut_on_a_character},
            {"invoices_unknown_key_cut_on_a_character", t_invoices_unknown_key_cut_on_a_character},
            {"books_unknown_key_at_the_top", t_books_unknown_key_at_the_top},
            {"monthend_and_labour_unknown_key", t_monthend_and_labour_unknown_key},
            {"question_marks_control_and_delete_and_shows_empty_as_nothing",
             t_question_marks_control_and_delete_and_shows_empty_as_nothing})
