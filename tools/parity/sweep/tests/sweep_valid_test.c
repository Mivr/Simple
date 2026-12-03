#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/sweep/tests/sweepkit.h"

enum { ACTIONS = 99, JSON_ARENA = 262144, CHANGED_BYTES = 262144 };

static case_file file;
static char why_room[256];
static char json_room[JSON_ARENA];
static char case_one[SWEEP_CASE_BYTES];
static char case_two[SWEEP_CASE_BYTES];
static char changed_room[CHANGED_BYTES];
static _Alignas(16) char second_room[SWEEP_ARENA_BYTES];

static bool deliberately_broken(core_str_t arguments) {
    return core_str_eq(arguments, core_str_from_cstr("{")) || core_str_find(arguments, core_str_from_cstr("\\q")) != CORE_NPOS;
}

static bool parses(core_str_t arguments) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    return core_arena_init(&arena, json_room, sizeof json_room) && json_parse(&arena, arguments, NULL, &root, NULL) == JSON_OK;
}

static bool step_is_sound(const case_step *step) {
    core_str_t arguments = case_text(&file, step->call.arguments);
    if (step->kind != CASE_CALL || step->call.credential != CASE_AS_TOKEN || step->call.form != CASE_FORM_ACTION) {
        return false;
    }
    if (!core_str_eq(case_text(&file, step->call.who), core_str_from_cstr("caller01"))) {
        return false;
    }
    return parses(arguments) || deliberately_broken(arguments);
}

static bool case_is_sound(size_t index) {
    core_buf_t out;
    uint32_t step;
    if (!core_buf_init(&out, case_one, sizeof case_one) || sweep_write_case(sweepkit_list(), index, &out) != SWEEP_OK) {
        return false;
    }
    if (case_read(&file, core_buf_str(&out), &(core_buf_t){why_room, sizeof why_room, 0, false}) != CASE_OK) {
        return false;
    }
    for (step = 0; step < file.step_count; step++) {
        if (!step_is_sound(&file.step[step])) {
            return false;
        }
    }
    return file.step_count >= 6 && file.step_count < CASE_STEPS;
}

static void t_every_case_is_a_case_file_of_sound_calls(ctest_t *test) {
    size_t index;
    size_t sound = 0;
    for (index = 0; index < ACTIONS; index++) {
        sound += case_is_sound(index) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, sound, ACTIONS);
}

static bool same_text(size_t index, const sweep_list_t *second) {
    core_buf_t first_out;
    core_buf_t second_out;
    if (!core_buf_init(&first_out, case_one, sizeof case_one) || !core_buf_init(&second_out, case_two, sizeof case_two)) {
        return false;
    }
    if (sweep_write_case(sweepkit_list(), index, &first_out) != SWEEP_OK || sweep_write_case(second, index, &second_out) != SWEEP_OK) {
        return false;
    }
    return core_str_eq(core_buf_str(&first_out), core_buf_str(&second_out)) && core_buf_len(&first_out) > 100;
}

static void t_same_schema_same_cases(ctest_t *test) {
    core_arena_t arena;
    sweep_list_t second;
    size_t index;
    size_t same = 0;
    CHECK(test, core_arena_init(&arena, second_room, sizeof second_room));
    CHECK_EQ_I64(test, sweep_load(&second, &arena, sweepkit_golden()), SWEEP_OK);
    for (index = 0; index < ACTIONS; index++) {
        same += same_text(index, &second) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, same, ACTIONS);
}

static bool changed_schema_list(sweep_list_t *list, core_arena_t *arena) {
    core_str_t golden = sweepkit_golden();
    core_str_t part = core_str_from_cstr("\"entry_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":6144");
    size_t where = core_str_find(golden, part);
    if (where == CORE_NPOS || golden.len > sizeof changed_room || !core_arena_init(arena, second_room, sizeof second_room)) {
        return false;
    }
    memcpy(changed_room, golden.ptr, golden.len);
    changed_room[where + part.len - 1u] = '5';
    return sweep_load(list, arena, (core_str_t){changed_room, golden.len}) == SWEEP_OK;
}

static void t_another_schema_gives_other_cases(ctest_t *test) {
    core_arena_t arena;
    sweep_list_t changed;
    core_buf_t out;
    size_t index = 0;
    CHECK(test, changed_schema_list(&changed, &arena));
    CHECK(test, sweepkit_index_of("cash.void", &index));
    CHECK(test, core_buf_init(&out, case_one, sizeof case_one));
    CHECK_EQ_I64(test, sweep_write_case(&changed, index, &out), SWEEP_OK);
    CHECK(test, sweepkit_has_line(core_buf_cstr(&out), "call token:caller01 cash.void {\"entry_id\":6146,\"reason\":\"a\"}"));
    CHECK(test, sweepkit_has_line(core_buf_cstr(&out), "call token:caller01 cash.void {\"entry_id\":6145,\"reason\":\"a\"}"));
    CHECK(test, !sweepkit_has_line(core_buf_cstr(&out), "call token:caller01 cash.void {\"entry_id\":6144,\"reason\":\"a\"}"));
}

static void t_the_largest_case_leaves_room(ctest_t *test) {
    size_t index;
    size_t largest = 0;
    core_buf_t out;
    for (index = 0; index < ACTIONS; index++) {
        CHECK(test, core_buf_init(&out, case_one, sizeof case_one));
        CHECK_EQ_I64(test, sweep_write_case(sweepkit_list(), index, &out), SWEEP_OK);
        largest = core_buf_len(&out) > largest ? core_buf_len(&out) : largest;
    }
    CHECK(test, largest > 10000);
    CHECK(test, largest < SWEEP_CASE_BYTES / 2u);
}

CTEST_SUITE("sweep_valid", {"every_case_is_a_case_file_of_sound_calls", t_every_case_is_a_case_file_of_sound_calls},
            {"same_schema_same_cases", t_same_schema_same_cases}, {"another_schema_gives_other_cases", t_another_schema_gives_other_cases},
            {"the_largest_case_leaves_room", t_the_largest_case_leaves_room})
