#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/calendar/calcase_cases.h"

enum { FIRST_SWEEP = 11, WHY_BYTES = 1024 };

static case_file file;
static char text_room[CALCASE_CASE_TEXT_BYTES];
static char other_room[CALCASE_CASE_TEXT_BYTES];
static char why_room[WHY_BYTES];

static bool text_of(size_t index, char *room, core_buf_t *text) {
    return core_buf_init(text, room, CALCASE_CASE_TEXT_BYTES) && calcase_case_text(&calcase_cases[index], text);
}

static bool is_case(size_t index, uint32_t *steps) {
    core_buf_t text;
    core_buf_t why;
    bool read = text_of(index, text_room, &text) && core_buf_init(&why, why_room, sizeof why_room);
    read = read && case_read(&file, core_buf_str(&text), &why) == CASE_OK;
    *steps = read ? file.step_count : 0;
    return read;
}

static void t_every_case_is_a_case(ctest_t *test) {
    uint32_t steps;
    CHECK_EQ_U64(test, calcase_case_count, 20);
    for (size_t index = 0; index < calcase_case_count; index++) {
        CHECK(test, is_case(index, &steps));
        CHECK(test, steps > 0);
    }
}

static bool id_of(size_t index, core_str_t *case_id) {
    core_buf_t text;
    return text_of(index, text_room, &text) && calcase_case_id(core_buf_str(&text), case_id);
}

static void t_case_ids_are_distinct(ctest_t *test) {
    static char first_id[CASE_ID_MAX + 1];
    core_str_t first;
    core_str_t second;
    for (size_t index = 0; index < calcase_case_count; index++) {
        CHECK(test, id_of(index, &first));
        memcpy(first_id, first.ptr, first.len);
        first = (core_str_t){first_id, first.len};
        for (size_t other = index + 1; other < calcase_case_count; other++) {
            CHECK(test, id_of(other, &second));
            CHECK(test, !core_str_eq(first, second));
        }
    }
}

static void t_every_case_belongs_to_a_listed_group(ctest_t *test) {
    size_t members[CALCASE_GROUPS] = {0};
    for (size_t index = 0; index < calcase_case_count; index++) {
        bool listed = false;
        for (size_t group = 0; group < CALCASE_GROUPS; group++) {
            bool same = strcmp(calcase_groups[group], calcase_cases[index].group) == 0;
            members[group] += same ? 1u : 0u;
            listed = listed || same;
        }
        CHECK(test, listed);
    }
    for (size_t group = 0; group < CALCASE_GROUPS; group++) {
        CHECK(test, members[group] > 0);
    }
}

static void t_same_schema_same_cases(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    for (size_t index = FIRST_SWEEP; index < calcase_case_count; index++) {
        CHECK(test, text_of(index, text_room, &first));
        CHECK(test, text_of(index, other_room, &second));
        CHECK(test, core_str_eq(core_buf_str(&first), core_buf_str(&second)));
    }
}

static bool sweep_head(size_t index, const char *head) {
    core_buf_t text;
    return text_of(index, text_room, &text) && core_str_starts_with(core_buf_str(&text), core_str_from_cstr(head));
}

static void t_a_sweep_variant_changes_the_id_and_the_seed(ctest_t *test) {
    uint32_t bare;
    uint32_t typical;
    CHECK(test, is_case(FIRST_SWEEP, &bare));
    CHECK(test, is_case(FIRST_SWEEP + 1, &typical));
    CHECK_EQ_U64(test, typical, bare);
    CHECK(test, sweep_head(FIRST_SWEEP, "case sweep-calendar-upcoming\nat 1760000000\n"));
    CHECK(test, sweep_head(FIRST_SWEEP + 1, "case sweep-calendar-upcoming-typical\nat 1760000000\n"));
    CHECK(test, sweep_head(FIRST_SWEEP + 2, "case sweep-calendar-upcoming-nights\n"));
    CHECK_EQ_I64(test, calcase_cases[FIRST_SWEEP].seed, CALCASE_SEED_EMPTY);
    CHECK_EQ_I64(test, calcase_cases[FIRST_SWEEP + 1].seed, CALCASE_SEED_TYPICAL);
    CHECK_EQ_I64(test, calcase_cases[FIRST_SWEEP + 2].seed, CALCASE_SEED_NIGHTS);
}

static void t_a_missing_definition_is_refused(ctest_t *test) {
    core_buf_t text;
    CHECK(test, core_buf_init(&text, text_room, sizeof text_room));
    CHECK(test, !calcase_case_text(NULL, &text));
    CHECK(test, !calcase_case_text(&calcase_cases[0], NULL));
}

static char lowered(core_str_t text, size_t index) {
    char letter = index < text.len ? text.ptr[index] : 0;
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + ('a' - 'A')) : letter;
}

static bool has_prefix_after(core_str_t text, size_t at_sign, const char *prefix) {
    for (size_t index = 0; prefix[index] != 0; index++) {
        if (lowered(text, at_sign + 1 + index) != prefix[index]) {
            return false;
        }
    }
    return true;
}

static bool ends_an_address(char next) {
    return next == '@' || next == '"' || next == '\\' || next == '\n';
}

static bool address_is_an_example(core_str_t text, size_t at_sign) {
    char next = at_sign + 1 < text.len ? text.ptr[at_sign + 1] : '"';
    return ends_an_address(next) || has_prefix_after(text, at_sign, "example.") || has_prefix_after(text, at_sign, "eeeeeeeeee");
}

static void t_every_address_in_a_case_is_an_example_address(ctest_t *test) {
    core_buf_t text;
    for (size_t index = 0; index < FIRST_SWEEP; index++) {
        core_str_t all;
        CHECK(test, text_of(index, text_room, &text));
        all = core_buf_str(&text);
        for (size_t at_sign = 0; at_sign < all.len; at_sign++) {
            CHECK(test, all.ptr[at_sign] != '@' || address_is_an_example(all, at_sign));
        }
    }
}

CTEST_SUITE("calcase_cases",
            {"every_case_is_a_case", t_every_case_is_a_case},
            {"case_ids_are_distinct", t_case_ids_are_distinct},
            {"every_case_belongs_to_a_listed_group", t_every_case_belongs_to_a_listed_group},
            {"same_schema_same_cases", t_same_schema_same_cases},
            {"a_sweep_variant_changes_the_id_and_the_seed", t_a_sweep_variant_changes_the_id_and_the_seed},
            {"a_missing_definition_is_refused", t_a_missing_definition_is_refused},
            {"every_address_in_a_case_is_an_example_address", t_every_address_in_a_case_is_an_example_address})
