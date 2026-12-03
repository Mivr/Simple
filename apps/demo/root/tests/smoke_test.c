#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/root/tests/kit.h"

static void dump(void) {
    for (uint32_t index = 0; index < hostsim_line_count(&kit_sim); index++) {
        fprintf(stderr, "LINE %llu %s\n", (unsigned long long)hostsim_line_at(&kit_sim, index)->said_ms, hostsim_line_at(&kit_sim, index)->text);
    }
}

static void show(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&kit_sim, client);
    fprintf(stderr, "ANSWER %u: %.*s\n", client, (int)answer.len, answer.ptr);
}

static void t_smoke(ctest_t *test) {
    static const char INIT[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-26\",\"capabilities\":{},\"clientInfo\":{\"name\":\"t\",\"version\":\"1\"}}}";
    uint32_t first, second;
    CHECK(test, kit_bare(&demo_root_config));
    CHECK(test, hostsim_start(&kit_sim) == HOSTSIM_RUNNING);
    CHECK(test, kit_quiet());
    first = kit_tool(hostsim_now(&kit_sim), "add", "\"counter\":3,\"amount\":5");
    CHECK(test, kit_quiet());
    show(first);
    CHECK(test, hostsim_serve_keys(&kit_sim) > 0);
    CHECK(test, hostsim_run_for(&kit_sim, 120000) == HOSTSIM_RUNNING);
    fprintf(stderr, "keys age_known %u age %u rule used %u\n", kit_keys()->age_known, kit_keys()->age_s, hostsim_rule_used(&kit_sim, 1));
    second = kit_tool(hostsim_now(&kit_sim), "add", "\"counter\":3,\"amount\":5");
    first = kit_call(hostsim_now(&kit_sim), INIT);
    CHECK(test, kit_quiet());
    show(second);
    show(first);
    core_str_t want = kit_oracle(INIT, "", false);
    fprintf(stderr, "ORACLE %u %.*s\n", kit_oracle_status(), (int)want.len, want.ptr);
    want = kit_oracle(kit_tool_body("add", "\"counter\":3,\"amount\":5"), "Counter 3 is now 5 (changed by 5).\n", false);
    fprintf(stderr, "ORACLE %u %.*s\n", kit_oracle_status(), (int)want.len, want.ptr);
    fprintf(stderr, "total %lld members %u\n", (long long)kit_total(3), kit_members()->count);
    dump();
}

CTEST_SUITE("smoke", {"smoke", t_smoke})
