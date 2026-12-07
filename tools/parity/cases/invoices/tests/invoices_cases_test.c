#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/invoices/ivcase_cases.h"

enum { WHY_BYTES = 512, ACTIONS = 9, PEOPLE = 6, SETUP_FAMILIES = 3 };

static case_file file;
static char text_room[IVCASE_TEXT_BYTES];
static char other_room[IVCASE_TEXT_BYTES];
static char why_room[WHY_BYTES];

static const char *const actions[ACTIONS] = {"submit_file", "list_files", "submit_reading", "list", "get",
                                             "correct", "link_payment", "unlink_payment", "mark_not_invoice"};
static const char *const old_tools[ACTIONS] = {"submit_invoice_file", "list_invoice_files_to_read", "submit_invoice_reading",
                                               "list_invoices", "get_invoice", "correct_invoice", "link_invoice_payment",
                                               "unlink_invoice_payment", "mark_not_an_invoice"};
static const char *const families[1 + SETUP_FAMILIES] = {"invoices", "cash", "bank", "notifications"};
static const char *const people[PEOPLE] = {"caller01", "caller02", "caller03", "caller04", "caller05", "caller06"};

static bool read_def(size_t index, char *room, core_buf_t *text) {
    core_buf_t why;
    if (!core_buf_init(text, room, IVCASE_TEXT_BYTES) || !core_buf_init(&why, why_room, sizeof why_room)) {
        return false;
    }
    return ivcase_case_text(&ivcase_cases[index], text) && case_read(&file, core_buf_str(text), &why) == CASE_OK;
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
    for (size_t index = 0; index < ivcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        CHECK(test, file.step_count > 0);
        CHECK(test, ivcase_has_group(ivcase_cases[index].group));
    }
}

static void t_case_ids_are_distinct(ctest_t *test) {
    core_buf_t first;
    core_buf_t second;
    core_str_t first_id;
    core_str_t second_id;
    for (size_t index = 0; index < ivcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &first) && ivcase_case_id(core_buf_str(&first), &first_id));
        for (size_t other = index + 1; other < ivcase_case_count; other++) {
            CHECK(test, read_def(other, other_room, &second) && ivcase_case_id(core_buf_str(&second), &second_id));
            CHECK(test, !core_str_eq(first_id, second_id));
        }
    }
}

static bool sound_name(const case_step *step) {
    bool setup = text_in(step->call.family, families + 1, SETUP_FAMILIES);
    bool by_action = step->call.form == CASE_FORM_ACTION && (setup || (text_is(step->call.family, "invoices") &&
                     text_in(step->call.action, actions, ACTIONS)));
    bool by_tool = step->call.form == CASE_FORM_OLD_TOOL && text_in(step->call.tool, old_tools, ACTIONS);
    return by_action || by_tool;
}

static bool sound_call(const case_step *step) {
    if (step->call.credential == CASE_AS_TOKEN && !text_in(step->call.who, people, PEOPLE)) return false;
    if (step->call.credential == CASE_AS_RAW && !text_is(step->call.who, "garbage")) return false;
    return sound_name(step);
}

static void t_every_call_is_an_invoices_call_by_a_fixture_caller(ctest_t *test) {
    core_buf_t text;
    for (size_t index = 0; index < ivcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        for (uint32_t step = 0; step < file.step_count; step++) {
            if (file.step[step].kind == CASE_CALL) CHECK(test, sound_call(&file.step[step]));
        }
    }
}

static bool steps_hold(core_str_t text, const char *word) {
    core_str_t rest = text;
    while (rest.len > 0) {
        size_t end = core_str_find(rest, core_str_from_cstr("\n"));
        core_str_t line = {rest.ptr, end == CORE_NPOS ? rest.len : end};
        if (line.len > 0 && line.ptr[0] != '#' && core_str_find(line, core_str_from_cstr(word)) != CORE_NPOS) return true;
        if (end == CORE_NPOS) break;
        rest = (core_str_t){rest.ptr + end + 1u, rest.len - end - 1u};
    }
    return false;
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
    for (size_t index = 0; index < ivcase_case_count; index++) {
        CHECK(test, read_def(index, text_room, &text));
        CHECK(test, !steps_hold(core_buf_str(&text), "http"));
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
    for (size_t index = 0; index < ivcase_case_count; index++) {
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
    for (int seed = IVCASE_EMPTY; seed <= IVCASE_FULL; seed++) {
        CHECK(test, ivcase_seed_base((ivcase_seed)seed, &base));
        CHECK(test, base.len > 100);
        CHECK_EQ_U64(test, ivcase_seed_log((ivcase_seed)seed, &log), seed != IVCASE_EMPTY);
    }
}

CTEST_SUITE("invoices_cases", {"every_case_is_a_case", t_every_case_is_a_case},
            {"case_ids_are_distinct", t_case_ids_are_distinct},
            {"every_call_is_an_invoices_call_by_a_fixture_caller", t_every_call_is_an_invoices_call_by_a_fixture_caller},
            {"no_case_holds_a_host_a_token_or_an_address_outside_example", t_no_case_holds_a_host_a_token_or_an_address_outside_example},
            {"the_cases_call_every_action_by_both_names", t_the_cases_call_every_action_by_both_names},
            {"every_seed_has_its_base_and_the_logs_of_the_stored_seeds", t_every_seed_has_its_base_and_the_logs_of_the_stored_seeds})
