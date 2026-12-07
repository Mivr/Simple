#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people_view/tests/people_view_bench.h"

static const char *const ana = "person 1: Ana Example; email ana@example.com; active\n";
static const char *const old = "person 2: Old Example; email old@example.com; removed\n";
static const char *const ivan = "person 3: \xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD \xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80; no email; active\n";

static bool list_says(uint8_t include_removed, const char *expected) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    view_bench_reply reply = {.is_error = false, .text = expected};
    answered.include_removed = include_removed;
    if (include_removed > 1u) return view_bench_stored_reply_is(&answered, "", &reply);
    return view_bench_reply_is(&answered, "", &reply);
}

static void t_empty_list_states_a_count_of_zero(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    CHECK(test, list_says(0, "Active people: 0.\n"));
}

static void t_empty_list_with_removed_states_every_count(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    CHECK(test, list_says(1, "People: 0 (0 active, 0 removed).\n"));
}

static void t_removed_people_are_hidden_by_default(ctest_t *test) {
    char expected[256];
    CHECK(test, view_bench_seed_three());
    (void)snprintf(expected, sizeof expected, "Active people: 2.\n%s%s", ana, ivan);
    CHECK(test, list_says(0, expected));
}

static void t_include_removed_shows_everyone_in_id_order(ctest_t *test) {
    char expected[256];
    CHECK(test, view_bench_seed_three());
    (void)snprintf(expected, sizeof expected, "People: 3 (2 active, 1 removed).\n%s%s%s", ana, old, ivan);
    CHECK(test, list_says(1, expected));
}

static void t_list_head_counts_active_and_removed(ctest_t *test) {
    CHECK(test, people_view_bench_open());
    view_bench_people(5);
    view_bench_person(2, "Gone", "", false);
    view_bench_person(4, "Gone Too", "", false);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK(test, list_says(1, "People: 5 (3 active, 2 removed).\nperson 1: P1; no email; active\nperson 2: Gone; no email; removed\n"
                             "person 3: P3; no email; active\nperson 4: Gone Too; no email; removed\n"
                             "person 5: P5; no email; active\n"));
}

static void t_any_nonzero_flag_includes_the_removed(ctest_t *test) {
    char expected[256];
    CHECK(test, view_bench_seed_pair());
    (void)snprintf(expected, sizeof expected, "People: 2 (1 active, 1 removed).\n%s%s", ana, old);
    CHECK(test, list_says(200, expected));
}

static void fill_longest(uint32_t number) {
    char name[PEOPLE_NAME_MAX + 1];
    char email[PEOPLE_EMAIL_MAX + 1];
    (void)snprintf(name, sizeof name, "%03u", (unsigned)number);
    (void)snprintf(email, sizeof email, "%03u", (unsigned)number);
    memset(name + 3, 'N', PEOPLE_NAME_MAX - 3u);
    memset(email + 3, 'e', PEOPLE_EMAIL_MAX - 3u);
    name[PEOPLE_NAME_MAX] = 0;
    email[PEOPLE_EMAIL_MAX] = 0;
    email[PEOPLE_EMAIL_MAX - 12u] = '@';
    view_bench_person(number, name, email, number % 2u != 0u);
}

static size_t count_lines(core_str_t text) {
    size_t lines = 0;
    for (size_t index = 0; index < text.len; index++) lines += text.ptr[index] == '\n' ? 1u : 0u;
    return lines;
}

static void t_the_longest_list_is_whole_within_the_text_budget(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    core_str_t text;
    bool is_error = true;
    CHECK(test, people_view_bench_open());
    for (uint32_t number = 1; number <= PEOPLE_CAP; number++) fill_longest(number);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    answered.include_removed = 1;
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error));
    CHECK(test, !is_error && text.len <= 24000u);
    CHECK_EQ_U64(test, count_lines(text), PEOPLE_CAP + 1u);
    CHECK(test, strncmp(text.ptr, "People: 128 (64 active, 64 removed).\n", 37) == 0);
    CHECK(test, strstr(text.ptr, "not shown") == NULL);
    CHECK(test, strstr(text.ptr, "person 128: 128NNN") != NULL);
}

static void t_the_longest_active_list_shows_only_active_people(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    core_str_t text;
    bool is_error = true;
    CHECK(test, people_view_bench_open());
    for (uint32_t number = 1; number <= PEOPLE_CAP; number++) fill_longest(number);
    CHECK_EQ_I64(test, view_bench_publish(), EVTEST_OK);
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error));
    CHECK_EQ_U64(test, count_lines(text), PEOPLE_CAP / 2u + 1u);
    CHECK(test, strstr(text.ptr, "removed") == NULL);
}

static void t_a_full_list_of_short_entries_is_whole(ctest_t *test) {
    people_answered answered = people_view_bench_answered(PEOPLE_TOOL_LIST, PEOPLE_OUTCOME_READ, 0);
    core_str_t text;
    bool is_error = true;
    CHECK(test, view_bench_seed_full());
    CHECK_EQ_I64(test, people_view_bench_deliver(&answered, "", false), EVTEST_OK);
    CHECK(test, view_bench_rendered(&text, &is_error));
    CHECK_EQ_U64(test, count_lines(text), PEOPLE_CAP + 1u);
    CHECK(test, strstr(text.ptr, "person 128: P128; no email; active\n") != NULL);
}

CTEST_SUITE("people_view_list",
            {"empty_list_states_a_count_of_zero", t_empty_list_states_a_count_of_zero},
            {"empty_list_with_removed_states_every_count", t_empty_list_with_removed_states_every_count},
            {"removed_people_are_hidden_by_default", t_removed_people_are_hidden_by_default},
            {"include_removed_shows_everyone_in_id_order", t_include_removed_shows_everyone_in_id_order},
            {"list_head_counts_active_and_removed", t_list_head_counts_active_and_removed},
            {"any_nonzero_flag_includes_the_removed", t_any_nonzero_flag_includes_the_removed},
            {"the_longest_list_is_whole_within_the_text_budget", t_the_longest_list_is_whole_within_the_text_budget},
            {"the_longest_active_list_shows_only_active_people", t_the_longest_active_list_shows_only_active_people},
            {"a_full_list_of_short_entries_is_whole", t_a_full_list_of_short_entries_is_whole})
