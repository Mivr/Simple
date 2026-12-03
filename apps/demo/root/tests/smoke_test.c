#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/root/tests/kit.h"
#include "apps/demo/root/tests/variant.h"

static void t_smoke(ctest_t *test) {
    uint32_t client;
    uint64_t asked;
    CHECK(test, kit_serving(variant_tally_root()));
    asked = hostsim_now(&kit_sim);
    client = kit_tool(asked, "show", "\"counter\":63");
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, 104000), HOSTSIM_RUNNING);
    core_str_t answer = hostsim_answer_of(&kit_sim, client);
    fprintf(stderr, "asked %llu closed %llu ANSWER %.*s\n", (unsigned long long)asked, (unsigned long long)hostsim_client_of(&kit_sim, client)->closed_ms, (int)answer.len, answer.ptr);
    answer = kit_oracle(kit_tool_body("show", "\"counter\":63"), "x", true);
    fprintf(stderr, "ORACLE %.*s\n", (int)answer.len, answer.ptr);
    answer = kit_oracle(kit_tool_body("show", "\"counter\":63"), NULL, true);
    fprintf(stderr, "ORACLE FAIL %u %.*s\n", kit_oracle_status(), (int)answer.len, answer.ptr);
}

CTEST_SUITE("smoke", {"smoke", t_smoke})
