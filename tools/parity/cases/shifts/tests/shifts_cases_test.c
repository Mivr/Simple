#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/shifts/shcase_cases.h"

enum { WHY_BYTES = 512, ACTIONS = 10, PEOPLE = 5 };

static case_file file;
static char text_room[SHCASE_TEXT_BYTES];
static char other_room[SHCASE_TEXT_BYTES];
static char why_room[WHY_BYTES];

static const char *const actions[ACTIONS] = {"list",   "mine",          "assign",         "unassign",       "add",
                                             "remove", "list_defaults", "set_defaults",   "list_positions", "set_position"};
static const char *const old_tools[ACTIONS] = {"list_shifts",         "my_shifts",           "assign_shift",     "unassign_shift", "add_shift",
                                               "remove_shift",        "list_default_shifts", "set_default_shifts", "list_positions", "set_position"};
static const char *const people[PEOPLE] = {"caller01", "caller02", "caller03", "caller04", "caller05"};

static bool read_def(size_t index, char *room, core_buf_t *text) {
    core_buf_t why;
    if (!core_buf_init(text, room, SHCASE_TEXT_BYTES) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return false;
    }
    return shcase_case_text(&shcase_cases[index], text) && case_read(&file, core_buf_str(text), &why) == CASE_OK;
}

static bool text_is(case_span span, const char *expected) {
    return core_str_eq(case_text(&file, span), core_str_from_cstr(expected));
}

static bool text_in(case_span span, const char *const *list, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (text_is(span, list[index])) return true;
    }
    return false;
}

static void t_every_case_is_a_case(ctest_t *test) {
    core_buf_t text;
    for (size_t index = 0; index < shcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        CHECK(test, file.step_count > 0);
        CHECK(test, shcase_has_group(shcase_cases[index].group));
    }
}

static void t_case_ids_are_distinct(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    core_str_t first_id;
    core_str_t second_id;
    for (size_t index = 0; index < shcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &first) && shcase_case_id(core_buf_str(&first), &first_id));
        for (size_t other = index + 1; other < shcase_case_count; other++) {
            CHECK(test, read_def(other, other_room, &second) && shcase_case_id(core_buf_str(&second), &second_id));
            CHECK(test, !core_str_eq(first_id, second_id));
        }
    }
}

static bool sound_name(const case_step *step) {
    bool by_action = step->call.form == CASE_FORM_ACTION && text_is(step->call.family, "shifts") &&
                     text_in(step->call.action, actions, ACTIONS);
    bool by_tool = step->call.form == CASE_FORM_OLD_TOOL && text_in(step->call.tool, old_tools, ACTIONS);
    return by_action || by_tool;
}

static bool sound_call(const case_step *step) {
    if (step->call.credential == CASE_AS_TOKEN && !text_in(step->call.who, people, PEOPLE)) return false;
    if (step->call.credential == CASE_AS_RAW && !text_is(step->call.who, "garbage")) return false;
    return sound_name(step);
}

static void t_every_call_is_a_shifts_call_by_a_fixture_caller(ctest_t *test) {
    core_buf_t text;
    for (size_t index = 0; index < shcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        for (uint32_t step = 0; step < file.step_count; step++) {
            if (file.step[step].kind == CASE_CALL) CHECK(test, sound_call(&file.step[step]));
        }
    }
}

static bool addresses_are_fixtures(core_str_t text) {
    core_str_t rest = text;
    size_t found = core_str_find(rest, core_str_from_cstr("@"));
    while (found != CORE_NPOS) {
        rest = (core_str_t){rest.ptr + found + 1u, rest.len - found - 1u};
        if (!core_str_starts_with(rest, core_str_from_cstr("example."))) return false;
        found = core_str_find(rest, core_str_from_cstr("@"));
    }
    return true;
}

static void t_no_case_holds_a_host_a_token_or_an_address_outside_example(ctest_t *test) {
    core_buf_t text;
    for (size_t index = 0; index < shcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("http")) == CORE_NPOS);
        CHECK(test, core_str_find(core_buf_str(&text), core_str_from_cstr("eyJ")) == CORE_NPOS);
        CHECK(test, addresses_are_fixtures(core_buf_str(&text)));
    }
}

static void note_call(const case_step *step, bool seen_action[ACTIONS], bool seen_tool[ACTIONS]) {
    for (size_t index = 0; index < ACTIONS; index++) {
        if (step->call.form == CASE_FORM_ACTION && text_is(step->call.action, actions[index])) seen_action[index] = true;
        if (step->call.form == CASE_FORM_OLD_TOOL && text_is(step->call.tool, old_tools[index])) seen_tool[index] = true;
    }
}

static void t_the_cases_call_every_action_by_both_names(ctest_t *test) {
    bool seen_action[ACTIONS] = {false};
    bool seen_tool[ACTIONS] = {false};
    core_buf_t text;
    for (size_t index = 0; index < shcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        for (uint32_t step = 0; step < file.step_count; step++) {
            if (file.step[step].kind == CASE_CALL) note_call(&file.step[step], seen_action, seen_tool);
        }
    }
    for (size_t index = 0; index < ACTIONS; index++) {
        CHECK(test, seen_action[index]);
        CHECK(test, seen_tool[index]);
    }
}

static void t_every_seed_has_its_base_and_the_logs_of_the_stored_seeds(ctest_t *test) {
    core_str_t base;
    core_str_t log;
    for (int seed = SHCASE_EMPTY; seed <= SHCASE_GONE; seed++) {
        CHECK(test, shcase_seed_base((shcase_seed)seed, &base));
        CHECK(test, base.len > 100);
        CHECK_EQ_U64(test, shcase_seed_log((shcase_seed)seed, &log), seed != SHCASE_EMPTY);
    }
}

CTEST_SUITE("shifts_cases", {"every_case_is_a_case", t_every_case_is_a_case},
            {"case_ids_are_distinct", t_case_ids_are_distinct},
            {"every_call_is_a_shifts_call_by_a_fixture_caller", t_every_call_is_a_shifts_call_by_a_fixture_caller},
            {"no_case_holds_a_host_a_token_or_an_address_outside_example", t_no_case_holds_a_host_a_token_or_an_address_outside_example},
            {"the_cases_call_every_action_by_both_names", t_the_cases_call_every_action_by_both_names},
            {"every_seed_has_its_base_and_the_logs_of_the_stored_seeds", t_every_seed_has_its_base_and_the_logs_of_the_stored_seeds})
