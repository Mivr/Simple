#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/people/peopletool/tests/ptfx.h"

static void seed_three(ctest_t *t) {
    CHECK(t, ptfx_open());
    CHECK_EQ_U64(t, ptfx_seed("Ana Example", "ana@example.com"), 1);
    CHECK(t, ptfx_seed_removed("Old Example", "old@example.com"));
    CHECK_EQ_U64(t, ptfx_seed("Иван Пример", ""), 3);
    ptfx_forget_facts();
}

static void expect_list(ctest_t *t, const char *args, const char *expected) {
    bool is_error = true;
    CHECK(t, ptfx_call(PTFX_LIST, args, &is_error));
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ptfx_text(), expected);
    CHECK_EQ_U64(t, ptfx_n_facts(), 0);
}

static void t_empty_list_states_a_count_of_zero(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_list(t, NULL, "Active people: 0.\n");
}

static void t_empty_list_with_removed_states_every_count(ctest_t *t) {
    CHECK(t, ptfx_open());
    expect_list(t, "{\"include_removed\":true}", "People: 0 (0 active, 0 removed).\n");
}

static void t_removed_people_are_hidden_by_default(ctest_t *t) {
    seed_three(t);
    expect_list(t, NULL,
                "Active people: 2.\n"
                "person 1: Ana Example; email ana@example.com; active\n"
                "person 3: Иван Пример; no email; active\n");
}

static void t_include_removed_false_hides_removed_people(ctest_t *t) {
    seed_three(t);
    expect_list(t, "{\"include_removed\":false}",
                "Active people: 2.\n"
                "person 1: Ana Example; email ana@example.com; active\n"
                "person 3: Иван Пример; no email; active\n");
}

static void t_include_removed_shows_everyone_in_id_order(ctest_t *t) {
    seed_three(t);
    expect_list(t, "{\"include_removed\":true}",
                "People: 3 (2 active, 1 removed).\n"
                "person 1: Ana Example; email ana@example.com; active\n"
                "person 2: Old Example; email old@example.com; removed\n"
                "person 3: Иван Пример; no email; active\n");
}

static void t_empty_arguments_object_is_the_default(ctest_t *t) {
    seed_three(t);
    expect_list(t, "{}",
                "Active people: 2.\n"
                "person 1: Ana Example; email ana@example.com; active\n"
                "person 3: Иван Пример; no email; active\n");
}

static void fill(char *out, size_t n, char letter, unsigned number) {
    char digits[8];
    int k = snprintf(digits, sizeof digits, "%03u", number);
    memset(out, letter, n);
    memcpy(out, digits, (size_t)k);
    out[n] = 0;
}

static bool call_ok(ptfx_tool_t tool, const char *args) {
    bool is_error = true;
    return ptfx_call(tool, args, &is_error) && !is_error;
}

static bool seed_longest(unsigned number) {
    static char args[256];
    char name[PEOPLE_NAME_BYTES + 1];
    char email[PEOPLE_EMAIL_BYTES + 1];
    fill(name, PEOPLE_NAME_BYTES, 'N', number);
    fill(email, PEOPLE_EMAIL_BYTES, 'e', number);
    email[PEOPLE_EMAIL_BYTES - 12] = '@';
    snprintf(args, sizeof args, "{\"name\":\"%s\",\"email\":\"%s\"}", name, email);
    if (!call_ok(PTFX_ADD, args)) return false;
    if (number % 2 != 0) return true;
    snprintf(args, sizeof args, "{\"person\":%u}", number);
    return call_ok(PTFX_REMOVE, args);
}

static size_t count_lines(const char *text) {
    size_t n = 0;
    for (; *text != 0; text++) n += *text == '\n';
    return n;
}

static void t_the_longest_list_is_whole_within_the_text_budget(ctest_t *t) {
    bool is_error = true;
    unsigned number;
    bool seeded = ptfx_open();
    for (number = 1; number <= PEOPLE_CAP; number++) seeded = seeded && seed_longest(number);
    CHECK(t, seeded);
    CHECK(t, ptfx_call(PTFX_LIST, "{\"include_removed\":true}", &is_error));
    CHECK(t, !is_error);
    CHECK(t, ptfx_text_len() <= PTFX_TEXT_BUDGET);
    CHECK_EQ_U64(t, count_lines(ptfx_text()), PEOPLE_CAP + 1u);
    CHECK(t, strncmp(ptfx_text(), "People: 128 (64 active, 64 removed).\n", 37) == 0);
    CHECK(t, strstr(ptfx_text(), "not shown") == NULL);
    CHECK(t, strstr(ptfx_text(), "person 128: 128NNN") != NULL);
}

static void t_the_longest_active_list_shows_only_active_people(ctest_t *t) {
    bool is_error = true;
    unsigned number;
    bool seeded = ptfx_open();
    for (number = 1; number <= PEOPLE_CAP; number++) seeded = seeded && seed_longest(number);
    CHECK(t, seeded);
    CHECK(t, ptfx_call(PTFX_LIST, NULL, &is_error));
    CHECK(t, !is_error);
    CHECK_EQ_U64(t, count_lines(ptfx_text()), PEOPLE_CAP / 2u + 1u);
    CHECK(t, strstr(ptfx_text(), "removed") == NULL);
}

static void t_a_full_list_of_short_entries_is_whole(ctest_t *t) {
    bool is_error = true;
    char name[16];
    unsigned number;
    bool seeded = ptfx_open();
    for (number = 1; number <= PEOPLE_CAP; number++) {
        snprintf(name, sizeof name, "P%u", number);
        seeded = seeded && ptfx_seed(name, "") == number;
    }
    CHECK(t, seeded);
    CHECK(t, ptfx_call(PTFX_LIST, NULL, &is_error));
    CHECK_EQ_U64(t, count_lines(ptfx_text()), PEOPLE_CAP + 1u);
    CHECK(t, strstr(ptfx_text(), "person 128: P128; no email; active\n") != NULL);
}

CTEST_SUITE("peopletool_list",
    {"empty_list_states_a_count_of_zero", t_empty_list_states_a_count_of_zero},
    {"empty_list_with_removed_states_every_count", t_empty_list_with_removed_states_every_count},
    {"removed_people_are_hidden_by_default", t_removed_people_are_hidden_by_default},
    {"include_removed_false_hides_removed_people", t_include_removed_false_hides_removed_people},
    {"include_removed_shows_everyone_in_id_order", t_include_removed_shows_everyone_in_id_order},
    {"empty_arguments_object_is_the_default", t_empty_arguments_object_is_the_default},
    {"the_longest_list_is_whole_within_the_text_budget", t_the_longest_list_is_whole_within_the_text_budget},
    {"the_longest_active_list_shows_only_active_people", t_the_longest_active_list_shows_only_active_people},
    {"a_full_list_of_short_entries_is_whole", t_a_full_list_of_short_entries_is_whole})
