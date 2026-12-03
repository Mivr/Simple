#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/j1.h"

static const char READER[] = "service_reader";

static bool serving(void) {
    return j1_init() && hostsim_start(&j1_sim) == HOSTSIM_RUNNING && hostsim_quiesce(&j1_sim) == HOSTSIM_RUNNING;
}

static bool answer_has(uint32_t client, const char *text) {
    core_str_t answer = hostsim_answer_of(&j1_sim, client);
    return answer.len > 0 && core_str_find(answer, core_str_from_cstr(text)) != CORE_NPOS;
}

static const endpoints_tool *tool_named(const endpoints_state *table, const char *name) {
    core_str_t wanted = core_str_from_cstr(name);
    for (uint16_t index = 0; table != NULL && index < table->menu.tool_count && index < ENDPOINTS_TOOLS_MAX; index++) {
        const endpoints_tool *tool = &table->menu.tools[index];
        core_str_t held = {(const char *)table->texts.bytes + tool->name.start, tool->name.bytes};
        if (tool->name.start + tool->name.bytes <= sizeof table->texts.bytes && core_str_eq(held, wanted)) return tool;
    }
    return NULL;
}

static void t_both_tools_are_held_in_slot_1_of_their_own_systems(ctest_t *test) {
    const endpoints_tool *alpha;
    const endpoints_tool *beta;
    CHECK(test, serving());
    alpha = tool_named(j1_table(), "alpha_echo");
    beta = tool_named(j1_table(), "beta_echo");
    CHECK(test, alpha != NULL && beta != NULL);
    if (alpha == NULL || beta == NULL) return;
    CHECK_EQ_U64(test, alpha->accepted, 1);
    CHECK_EQ_U64(test, beta->accepted, 1);
    CHECK_EQ_U64(test, alpha->address.system, J1_ALPHA + 1u);
    CHECK_EQ_U64(test, beta->address.system, J1_BETA + 1u);
    CHECK_EQ_U64(test, alpha->address.slot, J1_TOOL_SLOT);
    CHECK_EQ_U64(test, beta->address.slot, J1_TOOL_SLOT);
}

static void t_each_call_reaches_only_its_own_system(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    uint32_t third;
    CHECK(test, serving());
    first = j1_call("alpha", READER);
    second = j1_call("beta", READER);
    third = j1_call("alpha", READER);
    CHECK_EQ_I64(test, hostsim_quiesce(&j1_sim), HOSTSIM_RUNNING);
    CHECK(test, answer_has(first, "answered by system 1 slot 1 tool "));
    CHECK(test, answer_has(second, "answered by system 2 slot 1 tool "));
    CHECK(test, answer_has(third, "answered by system 1 slot 1 tool "));
    CHECK_EQ_U64(test, j1_book_of(J1_ALPHA)->asked, 2);
    CHECK_EQ_U64(test, j1_book_of(J1_BETA)->asked, 1);
    CHECK_EQ_U64(test, j1_book_of(J1_ALPHA)->last_system, J1_ALPHA + 1u);
    CHECK_EQ_U64(test, j1_book_of(J1_BETA)->last_system, J1_BETA + 1u);
    CHECK_EQ_U64(test, j1_book_of(J1_BETA)->last_slot, J1_TOOL_SLOT);
    CHECK_EQ_I64(test, hostsim_stop(&j1_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_ALPHA, J1_FOREIGN_REQUEST), 2);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_BETA, J1_FOREIGN_REQUEST), 1);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_ALPHA, J1_TOOL_ASKED), 2);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_BETA, J1_TOOL_ASKED), 1);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_FRONT, J1_REQUEST_1), 2);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_FRONT, J1_REQUEST_2), 1);
}

static void t_a_call_to_one_system_leaves_the_other_untouched(ctest_t *test) {
    uint32_t client;
    evreplay_report report;
    CHECK(test, serving());
    client = j1_call("beta", READER);
    CHECK_EQ_I64(test, hostsim_quiesce(&j1_sim), HOSTSIM_RUNNING);
    CHECK(test, answer_has(client, "answered by system 2 slot 1 tool "));
    CHECK_EQ_U64(test, j1_book_of(J1_ALPHA)->asked, 0);
    CHECK_EQ_U64(test, j1_book_of(J1_BETA)->asked, 1);
    CHECK_EQ_I64(test, hostsim_stop(&j1_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_ALPHA, J1_FOREIGN_REQUEST), 0);
    CHECK_EQ_U64(test, j1_kinds_in_file(J1_ALPHA, J1_TOOL_REPLY), 0);
    memset(&report, 0, sizeof report);
    CHECK_EQ_I64(test, hostsim_replay(&j1_sim, &report), EVREPLAY_SAME);
}

CTEST_SUITE("hostsim_j1",
            {"both_tools_are_held_in_slot_1_of_their_own_systems",
             t_both_tools_are_held_in_slot_1_of_their_own_systems},
            {"each_call_reaches_only_its_own_system", t_each_call_reaches_only_its_own_system},
            {"a_call_to_one_system_leaves_the_other_untouched", t_a_call_to_one_system_leaves_the_other_untouched})
