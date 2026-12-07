#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/books/bocase_cases.h"

enum { WHY_BYTES = 512, ACTIONS = 10, PEOPLE = 6, SETUPS = 9 };

static case_file file;
static char text_room[BOCASE_TEXT_BYTES];
static char other_room[BOCASE_TEXT_BYTES];
static char why_room[WHY_BYTES];

static const char *const actions[ACTIONS] = {"accounts", "set_account", "submit_statement", "submit_lines", "lines",
                                              "suggest", "apply_suggestions", "match", "unmatch", "void"};
static const char *const old_tools[ACTIONS] = {"list_bank_accounts", "set_bank_account", "submit_bank_statement", "submit_bank_lines",
                                                "list_bank_lines", "suggest_matches", "apply_certain_matches", "match_money",
                                                "dissolve_match", "void_bank_entry"};
static const char *const setups[SETUPS] = {"submit_file", "submit_reading", "link_payment", "get", "add", "void", "request_payment",
                                            "list_requests", "cancel_request"};
static const char *const setup_families[SETUPS] = {"invoices", "invoices", "invoices", "invoices", "cash", "cash", "bank", "bank", "bank"};
static const char *const month_actions[5] = {"confirm", "close", "status", "reopen", "export"};
static const char *const people[PEOPLE] = {"caller01", "caller02", "caller03", "caller04", "caller05", "caller06"};

static bool read_def(size_t index, char *room, core_buf_t *text) {
    core_buf_t why;
    if (!core_buf_init(text, room, BOCASE_TEXT_BYTES) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return false;
    }
    return bocase_case_text(&bocase_cases[index], text) && case_read(&file, core_buf_str(text), &why) == CASE_OK;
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
    for (size_t index = 0; index < bocase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        CHECK(test, file.step_count > 0);
        CHECK(test, bocase_has_group(bocase_cases[index].group));
    }
}

static void t_case_ids_are_distinct(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    core_str_t first_id;
    core_str_t second_id;
    for (size_t index = 0; index < bocase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &first) && bocase_case_id(core_buf_str(&first), &first_id));
        for (size_t other = index + 1; other < bocase_case_count; other++) {
            CHECK(test, read_def(other, other_room, &second) && bocase_case_id(core_buf_str(&second), &second_id));
            CHECK(test, !core_str_eq(first_id, second_id));
        }
    }
}

static bool is_setup(const case_step *step) {
    for (size_t index = 0; index < SETUPS; index++) {
        if (text_is(step->call.family, setup_families[index]) && text_is(step->call.action, setups[index])) return true;
    }
    return text_is(step->call.family, "monthend") && text_in(step->call.action, month_actions, 5);
}

static bool sound_name(const case_step *step) {
    bool by_action = step->call.form == CASE_FORM_ACTION && text_is(step->call.family, "books") &&
                     text_in(step->call.action, actions, ACTIONS);
    bool by_setup = step->call.form == CASE_FORM_ACTION && is_setup(step);
    bool by_tool = step->call.form == CASE_FORM_OLD_TOOL && text_in(step->call.tool, old_tools, ACTIONS);
    return by_action || by_setup || by_tool;
}

static bool sound_call(const case_step *step) {
    if (step->call.credential == CASE_AS_TOKEN && !text_in(step->call.who, people, PEOPLE)) return false;
    if (step->call.credential == CASE_AS_RAW && !text_is(step->call.who, "garbage")) return false;
    return sound_name(step);
}

static void t_every_call_is_a_books_or_setup_call_by_a_fixture_caller(ctest_t *test) {
    core_buf_t text;
    for (size_t index = 0; index < bocase_case_count; index++) {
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
    for (size_t index = 0; index < bocase_case_count; index++) {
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
    for (size_t index = 0; index < bocase_case_count; index++) {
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
    for (int seed = BOCASE_EMPTY; seed <= BOCASE_STORY; seed++) {
        CHECK(test, bocase_seed_base((bocase_seed)seed, &base));
        CHECK(test, base.len > 100);
        CHECK_EQ_U64(test, bocase_seed_log((bocase_seed)seed, &log), seed != BOCASE_EMPTY);
    }
}

CTEST_SUITE("books_cases", {"every_case_is_a_case", t_every_case_is_a_case},
            {"case_ids_are_distinct", t_case_ids_are_distinct},
            {"every_call_is_a_books_or_setup_call_by_a_fixture_caller", t_every_call_is_a_books_or_setup_call_by_a_fixture_caller},
            {"no_case_holds_a_host_a_token_or_an_address_outside_example", t_no_case_holds_a_host_a_token_or_an_address_outside_example},
            {"the_cases_call_every_action_by_both_names", t_the_cases_call_every_action_by_both_names},
            {"every_seed_has_its_base_and_the_logs_of_the_stored_seeds", t_every_seed_has_its_base_and_the_logs_of_the_stored_seeds})
