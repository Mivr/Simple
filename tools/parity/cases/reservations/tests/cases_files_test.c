#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "tools/parity/case/case.h"
#include "tools/parity/golden/tools_list.h"
#include "tools/parity/sweep/sweep.h"
#include "tools/parity/cases/reservations/case_argument_checks.h"
#include "tools/parity/cases/reservations/case_book_flow.h"
#include "tools/parity/cases/reservations/case_book_forms.h"
#include "tools/parity/cases/reservations/case_changes_full.h"
#include "tools/parity/cases/reservations/case_empty_mirror.h"
#include "tools/parity/cases/reservations/case_ended_event.h"
#include "tools/parity/cases/reservations/case_every_action_with_no_arguments.h"
#include "tools/parity/cases/reservations/case_last_change_at_the_top.h"
#include "tools/parity/cases/reservations/case_paging_and_seed_records.h"
#include "tools/parity/cases/reservations/case_pool.h"
#include "tools/parity/cases/reservations/case_restart_keeps_the_book.h"
#include "tools/parity/cases/reservations/case_store_full.h"
#include "tools/parity/cases/reservations/case_text_edges.h"
#include "tools/parity/cases/reservations/case_texts_do_not_fit.h"
#include "tools/parity/cases/reservations/case_tools_and_initialize.h"

enum { WHY_BYTES = 512, CASE_FILES = 15, ACTIONS = 6, NAME_BYTES = 64, LIST_ARENA = SWEEP_ARENA_BYTES };

typedef struct {
    const unsigned char *text;
    const size_t *length;
    const char *name;
} case_row;

static const case_row rows[CASE_FILES] = {
    {case_argument_checks_text, &case_argument_checks_text_len, "argument-checks"},
    {case_book_flow_text, &case_book_flow_text_len, "book-flow"},
    {case_book_forms_text, &case_book_forms_text_len, "book-forms"},
    {case_changes_full_text, &case_changes_full_text_len, "changes-full"},
    {case_empty_mirror_text, &case_empty_mirror_text_len, "empty-mirror"},
    {case_ended_event_text, &case_ended_event_text_len, "ended-event"},
    {case_every_action_with_no_arguments_text, &case_every_action_with_no_arguments_text_len, "every-action-with-no-arguments"},
    {case_last_change_at_the_top_text, &case_last_change_at_the_top_text_len, "last-change-at-the-top"},
    {case_paging_and_seed_records_text, &case_paging_and_seed_records_text_len, "paging-and-seed-records"},
    {case_pool_text, &case_pool_text_len, "pool"},
    {case_restart_keeps_the_book_text, &case_restart_keeps_the_book_text_len, "restart-keeps-the-book"},
    {case_store_full_text, &case_store_full_text_len, "store-full"},
    {case_text_edges_text, &case_text_edges_text_len, "text-edges"},
    {case_texts_do_not_fit_text, &case_texts_do_not_fit_text_len, "texts-do-not-fit"},
    {case_tools_and_initialize_text, &case_tools_and_initialize_text_len, "tools-and-initialize"},
};

static const char *const actions[ACTIONS] = {"list", "get", "update", "cancel", "reinstate", "book"};
static const char *const old_tools[ACTIONS] = {"list_reservations", "get_reservation",       "update_reservation",
                                               "cancel_reservation", "reinstate_reservation", "book_reservation"};
static const char *const people[] = {"caller01", "caller02", "caller03"};

static case_file file;
static char why_room[WHY_BYTES];
static _Alignas(16) char list_room[LIST_ARENA];
static char sweep_room[SWEEP_CASE_BYTES];
static char name_room[NAME_BYTES];

static bool read_row(const case_row *row) {
    core_buf_t why;
    core_str_t bytes = {(const char *)row->text, *row->length};
    return core_buf_init(&why, why_room, sizeof why_room) && case_read(&file, bytes, &why) == CASE_OK;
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

static void t_every_case_file_reads_under_its_own_id(ctest_t *test) {
    for (size_t index = 0; index < CASE_FILES; index++) {
        CHECK(test, read_row(&rows[index]));
        CHECK(test, file.step_count > 0);
        CHECK(test, text_is(file.case_id, rows[index].name));
    }
}

static bool sound_call(const case_step *step) {
    bool by_action = step->call.form == CASE_FORM_ACTION && text_is(step->call.family, "reservations") &&
                     text_in(step->call.action, actions, ACTIONS);
    bool by_tool = step->call.form == CASE_FORM_OLD_TOOL && text_in(step->call.tool, old_tools, ACTIONS);
    return by_action || by_tool;
}

static bool sound_credential(const case_step *step) {
    if (step->call.credential == CASE_AS_TOKEN) return text_in(step->call.who, people, 3);
    return step->call.credential == CASE_AS_NONE || text_is(step->call.who, "garbage");
}

static void t_every_call_is_a_reservations_call_by_a_fixture_caller(ctest_t *test) {
    for (size_t index = 0; index < CASE_FILES; index++) {
        CHECK(test, read_row(&rows[index]));
        for (uint32_t step = 0; step < file.step_count; step++) {
            if (file.step[step].kind != CASE_CALL) continue;
            CHECK(test, sound_call(&file.step[step]));
            CHECK(test, sound_credential(&file.step[step]));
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

static bool clean_bytes(const case_row *row) {
    core_str_t text = {(const char *)row->text, *row->length};
    if (core_str_find(text, core_str_from_cstr("http")) != CORE_NPOS) return false;
    if (core_str_find(text, core_str_from_cstr("eyJ")) != CORE_NPOS) return false;
    return addresses_are_fixtures(text);
}

static void t_no_case_holds_a_host_a_token_or_an_address_outside_example(ctest_t *test) {
    for (size_t index = 0; index < CASE_FILES; index++) CHECK(test, clean_bytes(&rows[index]));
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
    for (size_t index = 0; index < CASE_FILES; index++) {
        CHECK(test, read_row(&rows[index]));
        for (uint32_t step = 0; step < file.step_count; step++) {
            if (file.step[step].kind == CASE_CALL) note_call(&file.step[step], seen_action, seen_tool);
        }
    }
    for (size_t index = 0; index < ACTIONS; index++) {
        CHECK(test, seen_action[index]);
        CHECK(test, seen_tool[index]);
    }
}

static bool sweep_case_reads(const sweep_list_t *list, size_t index, const char *action) {
    core_buf_t name;
    core_buf_t out;
    core_buf_t why;
    char want[NAME_BYTES];
    if (!core_buf_init(&name, name_room, sizeof name_room) || sweep_case_name(list, index, &name) != SWEEP_OK) return false;
    if (strlen(action) + 14u > sizeof want) return false;
    strcpy(want, "reservations.");
    strcat(want, action);
    if (!core_str_eq(core_buf_str(&name), core_str_from_cstr(want))) return false;
    if (!core_buf_init(&out, sweep_room, sizeof sweep_room) || sweep_write_case(list, index, &out) != SWEEP_OK) return false;
    return core_buf_init(&why, why_room, sizeof why_room) && case_read(&file, core_buf_str(&out), &why) == CASE_OK;
}

static size_t sweep_index_of(const sweep_list_t *list, const char *action) {
    core_buf_t name;
    size_t total = sweep_action_count(list);
    char want[NAME_BYTES] = "reservations.";
    strcat(want, action);
    for (size_t index = 0; index < total; index++) {
        if (core_buf_init(&name, name_room, sizeof name_room) && sweep_case_name(list, index, &name) == SWEEP_OK &&
            core_str_eq(core_buf_str(&name), core_str_from_cstr(want))) {
            return index;
        }
    }
    return total;
}

static void t_the_sweep_has_a_case_for_each_of_the_six_actions(ctest_t *test) {
    core_arena_t arena;
    sweep_list_t list;
    core_str_t golden = {(const char *)golden_tools_list, golden_tools_list_len};
    CHECK(test, core_arena_init(&arena, list_room, sizeof list_room));
    CHECK_EQ_U64(test, sweep_load(&list, &arena, golden), SWEEP_OK);
    for (size_t index = 0; index < ACTIONS; index++) {
        size_t found = sweep_index_of(&list, actions[index]);
        CHECK(test, found < sweep_action_count(&list));
        CHECK(test, sweep_case_reads(&list, found, actions[index]));
    }
}

CTEST_SUITE("cases_reservations", {"every_case_file_reads_under_its_own_id", t_every_case_file_reads_under_its_own_id},
            {"every_call_is_a_reservations_call_by_a_fixture_caller", t_every_call_is_a_reservations_call_by_a_fixture_caller},
            {"no_case_holds_a_host_a_token_or_an_address_outside_example", t_no_case_holds_a_host_a_token_or_an_address_outside_example},
            {"the_cases_call_every_action_by_both_names", t_the_cases_call_every_action_by_both_names},
            {"the_sweep_has_a_case_for_each_of_the_six_actions", t_the_sweep_has_a_case_for_each_of_the_six_actions})
