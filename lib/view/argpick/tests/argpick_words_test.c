#include "ctest/ctest.h"
#include "lib/view/argpick/argpick.h"
#include "lib/view/argpick/tests/kit.h"

static const char status_text[] = "status must be open or one of idea, reported, accepted, confirmed, planned, "
                                  "in_progress, implemented, fixed, declined, duplicate, withdrawn";
static const char *const status_words[] = {"open",        "idea",        "reported", "accepted",
                                           "confirmed",   "planned",     "in_progress", "implemented",
                                           "fixed",       "declined",    "duplicate", "withdrawn"};
static const args_keys status_table = {.names = status_words, .count = 12};
static const argpick_choice status_choice = {.words = &status_table};
static const args_field status_field = {.name = "status", .wrong = status_text};

static const char *const system_words[] = {"pos", "access", "website", "viva"};
static const args_keys system_table = {.names = system_words,
                                       .count = 4,
                                       .echo = ARGS_ECHO_RAW,
                                       .before = "Bad argument system: no outside system is named \"",
                                       .after = "\"; the names are "};
static const argpick_choice system_choice = {.words = &system_table, .closing = "."};
static const args_field system_field = {.name = "system", .wrong = "Bad argument system: it must be a string."};

static const char *const alert_words[] = {"open", "done", "all"};
static const args_keys alert_table = {.names = alert_words, .count = 3};
static const argpick_choice alert_choice = {.words = &alert_table};
static const args_field alert_field = {.name = "status", .wrong = "status: give open, done or all."};

static void t_folded_word_folds_case_and_reads_space_and_dash_as_underscore(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"status\":\"open\"}", ARGS_GIVEN, "", "0"},
        {"{\"status\":\"Open\"}", ARGS_GIVEN, "", "0"},
        {"{\"status\":\"In Progress\"}", ARGS_GIVEN, "", "6"},
        {"{\"status\":\"IN-PROGRESS\"}", ARGS_GIVEN, "", "6"},
        {"{\"status\":\"in_Progress\"}", ARGS_GIVEN, "", "6"},
        {"{\"status\":\"FIXED\"}", ARGS_GIVEN, "", "8"},
        {"{\"status\":\"withdrawn\"}", ARGS_GIVEN, "", "11"},
        {"{\"status\":\" open\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"open \"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"in  progress\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"inprogress\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"in\\tprogress\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"\\u043epen\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":7}", ARGS_FAILED, status_text, NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_CHOICE, {.choice = argpick_folded_word}, &status_field, &status_choice, rows,
                       sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_folded_word_folds_only_the_given_text(ctest_t *test) {
    static const char *const upper_words[] = {"Open", "in progress"};
    static const args_keys upper_table = {.names = upper_words, .count = 2};
    static const argpick_choice upper_choice = {.words = &upper_table};
    static const kit_row rows[] = {
        {"{\"status\":\"Open\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"open\"}", ARGS_FAILED, status_text, NULL},
        {"{\"status\":\"in progress\"}", ARGS_FAILED, status_text, NULL},
    };
    kit_table table = {KIT_CHOICE, {.choice = argpick_folded_word}, &status_field, &upper_choice, rows, 3};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_ascii_word_folds_both_sides_and_lists_the_words(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"system\":\"POS\"}", ARGS_GIVEN, "", "0"},
        {"{\"system\":\"Viva\"}", ARGS_GIVEN, "", "3"},
        {"{\"system\":\"WebSite\"}", ARGS_GIVEN, "", "2"},
        {"{\"system\":\"till \"}", ARGS_FAILED,
         "Bad argument system: no outside system is named \"till \"; the names are pos, access, website, viva.", NULL},
        {"{\"system\":\"\"}", ARGS_FAILED,
         "Bad argument system: no outside system is named \"\"; the names are pos, access, website, viva.", NULL},
        {"{\"system\":\"a\\nb\"}", ARGS_FAILED,
         "Bad argument system: no outside system is named \"a\nb\"; the names are pos, access, website, viva.", NULL},
        {"{\"system\":\"web-site\"}", ARGS_FAILED,
         "Bad argument system: no outside system is named \"web-site\"; the names are pos, access, website, viva.",
         NULL},
        {"{\"system\":3}", ARGS_FAILED, "Bad argument system: it must be a string.", NULL},
        {"{\"system\":null}", ARGS_FAILED, "Bad argument system: it must be a string.", NULL},
    };
    kit_table table = {KIT_CHOICE, {.choice = argpick_ascii_word}, &system_field, &system_choice, rows,
                       sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_ascii_word_echo_is_cut_at_64_bytes(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"system\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab\"}", ARGS_FAILED,
         "Bad argument system: no outside system is named \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
         "\"; the names are pos, access, website, viva.",
         NULL},
        {"{\"system\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\u00e9\"}", ARGS_FAILED,
         "Bad argument system: no outside system is named \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
         "\"; the names are pos, access, website, viva.",
         NULL},
    };
    kit_table table = {KIT_CHOICE, {.choice = argpick_ascii_word}, &system_field, &system_choice, rows, 2};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_exact_word_takes_only_the_same_bytes(ctest_t *test) {
    static const kit_row rows[] = {
        {"{\"status\":\"open\"}", ARGS_GIVEN, "", "0"},
        {"{\"status\":\"all\"}", ARGS_GIVEN, "", "2"},
        {"{\"status\":\"Open\"}", ARGS_FAILED, "status: give open, done or all.", NULL},
        {"{\"status\":\"open \"}", ARGS_FAILED, "status: give open, done or all.", NULL},
        {"{\"status\":\"\"}", ARGS_FAILED, "status: give open, done or all.", NULL},
        {"{\"status\":[\"open\"]}", ARGS_FAILED, "status: give open, done or all.", NULL},
        {"{}", ARGS_ABSENT, "", NULL},
    };
    kit_table table = {KIT_CHOICE, {.choice = argpick_exact_word}, &alert_field, &alert_choice, rows,
                       sizeof rows / sizeof rows[0]};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

static void t_the_three_word_rules_split_on_case_and_dashes(ctest_t *test) {
    static const kit_row folded[] = {{"{\"status\":\"Al-l\"}", ARGS_FAILED, "status: give open, done or all.", NULL},
                                     {"{\"status\":\"ALL\"}", ARGS_GIVEN, "", "2"}};
    static const kit_row ascii[] = {{"{\"status\":\"ALL\"}", ARGS_GIVEN, "", "2"}};
    static const kit_row exact[] = {{"{\"status\":\"ALL\"}", ARGS_FAILED, "status: give open, done or all.", NULL}};
    kit_table table = {KIT_CHOICE, {.choice = argpick_folded_word}, &alert_field, &alert_choice, folded, 2};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    table = (kit_table){KIT_CHOICE, {.choice = argpick_ascii_word}, &alert_field, &alert_choice, ascii, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
    table = (kit_table){KIT_CHOICE, {.choice = argpick_exact_word}, &alert_field, &alert_choice, exact, 1};
    CHECK_EQ_STR(test, kit_rows(&table), "");
}

CTEST_SUITE("argpick_words",
            {"folded_word_folds_case_and_reads_space_and_dash_as_underscore",
             t_folded_word_folds_case_and_reads_space_and_dash_as_underscore},
            {"folded_word_folds_only_the_given_text", t_folded_word_folds_only_the_given_text},
            {"ascii_word_folds_both_sides_and_lists_the_words", t_ascii_word_folds_both_sides_and_lists_the_words},
            {"ascii_word_echo_is_cut_at_64_bytes", t_ascii_word_echo_is_cut_at_64_bytes},
            {"exact_word_takes_only_the_same_bytes", t_exact_word_takes_only_the_same_bytes},
            {"the_three_word_rules_split_on_case_and_dashes", t_the_three_word_rules_split_on_case_and_dashes})
