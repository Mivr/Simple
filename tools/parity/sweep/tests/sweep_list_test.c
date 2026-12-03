#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/sweep/tests/sweepkit.h"

enum { FAMILIES = 15, ACTIONS = 99, ARENA_BYTES = 262144 };

static char arena_room[ARENA_BYTES];
static char name_room[64];

static const char *name_of(size_t index) {
    core_buf_t name;
    if (!core_buf_init(&name, name_room, sizeof name_room) || sweep_case_name(sweepkit_list(), index, &name) != SWEEP_OK) {
        return "";
    }
    return core_buf_cstr(&name);
}

static sweep_rc load_text(const char *text, size_t length) {
    core_arena_t arena;
    sweep_list_t list;
    if (!core_arena_init(&arena, arena_room, sizeof arena_room)) {
        return SWEEP_E_ARG;
    }
    return sweep_load(&list, &arena, (core_str_t){text, length});
}

static void t_loads_the_golden_list(ctest_t *test) {
    CHECK(test, sweepkit_list() != NULL);
    CHECK_EQ_U64(test, sweepkit_list()->tool_count, FAMILIES);
    CHECK_EQ_U64(test, sweep_action_count(sweepkit_list()), ACTIONS);
    CHECK_EQ_U64(test, sweep_action_count(NULL), 0);
}

static void t_names_every_case_family_dot_action(ctest_t *test) {
    CHECK_EQ_STR(test, name_of(0), "calendar.upcoming");
    CHECK_EQ_STR(test, name_of(1), "calendar.find");
    CHECK_EQ_STR(test, name_of(3), "people.list");
    CHECK_EQ_STR(test, name_of(ACTIONS - 1), "labour.export");
}

static void t_refuses_a_list_it_cannot_read(ctest_t *test) {
    static const char not_json[] = "tools";
    static const char no_tools[] = "{\"result\":{}}";
    static const char no_action_line[] =
        "{\"result\":{\"tools\":[{\"name\":\"t\",\"description\":\"d\",\"inputSchema\":{\"properties\":{\"action\":{\"enum\":[\"go\"]}}}}]}}";
    CHECK_EQ_I64(test, load_text(not_json, sizeof not_json - 1u), SWEEP_E_LIST);
    CHECK_EQ_I64(test, load_text(no_tools, sizeof no_tools - 1u), SWEEP_E_LIST);
    CHECK_EQ_I64(test, load_text(no_action_line, sizeof no_action_line - 1u), SWEEP_E_LIST);
    CHECK_EQ_I64(test, load_text(NULL, 5), SWEEP_E_ARG);
    CHECK_EQ_I64(test, sweep_load(NULL, NULL, sweepkit_golden()), SWEEP_E_ARG);
}

static void t_refuses_an_argument_the_schema_does_not_have(ctest_t *test) {
    static const char text[] =
        "{\"result\":{\"tools\":[{\"name\":\"t\",\"description\":\"- go (old): x. Arguments: ghost (required).\","
        "\"inputSchema\":{\"properties\":{\"action\":{\"enum\":[\"go\"]}}}}]}}";
    CHECK_EQ_I64(test, load_text(text, sizeof text - 1u), SWEEP_E_LIST);
}

static void t_refuses_a_bad_index_and_a_small_buffer(ctest_t *test) {
    char room[8];
    core_buf_t small;
    CHECK(test, core_buf_init(&small, room, sizeof room));
    CHECK_EQ_I64(test, sweep_write_case(sweepkit_list(), ACTIONS, &small), SWEEP_E_INDEX);
    CHECK_EQ_I64(test, sweep_write_case(sweepkit_list(), 0, &small), SWEEP_E_FULL);
    CHECK_EQ_I64(test, sweep_write_case(sweepkit_list(), 0, NULL), SWEEP_E_ARG);
    CHECK_EQ_I64(test, sweep_write_case(NULL, 0, &small), SWEEP_E_ARG);
    CHECK_EQ_I64(test, sweep_case_name(sweepkit_list(), ACTIONS, &small), SWEEP_E_INDEX);
    CHECK_EQ_STR(test, sweep_rc_text(SWEEP_E_FULL), "the case does not fit");
    CHECK_EQ_STR(test, sweep_rc_text((sweep_rc)99), "unknown");
}

CTEST_SUITE("sweep_list", {"loads_the_golden_list", t_loads_the_golden_list},
            {"names_every_case_family_dot_action", t_names_every_case_family_dot_action},
            {"refuses_a_list_it_cannot_read", t_refuses_a_list_it_cannot_read},
            {"refuses_an_argument_the_schema_does_not_have", t_refuses_an_argument_the_schema_does_not_have},
            {"refuses_a_bad_index_and_a_small_buffer", t_refuses_a_bad_index_and_a_small_buffer})
