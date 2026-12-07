#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "apps/demo/root/tests/variant.h"
#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/caller/caller.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/mod/http/http.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/system/demo_front_table.h"
#include "systems/demo_front/system/front_system.h"

enum { GENERIC = 9, FRONT_NUMBER = KIT_FRONT + 1 };

static const char TOOLS_LIST[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\"}";

static const ev_module *const generic[GENERIC] = {&http_module,      &mcpserve_module, &reply_module,
                                                  &caller_module,    &endpoints_module, &declare_module,
                                                  &signin_module,    &fetch_module,    &outcall_module};

static bool is_generic(const ev_module *module) {
    for (uint32_t index = 0; index < GENERIC; index++) {
        if (generic[index] == module) return true;
    }
    return false;
}

static void t_front_holds_only_declarations(ctest_t *test) {
    const declare_endpoint *row = &demo_front_endpoints[0];
    CHECK_EQ_U64(test, demo_front_system.subsystem_count, 1);
    CHECK_EQ_U64(test, demo_front_system.subsystems[0].instance_count, FRONT_INSTANCES);
    for (uint16_t index = 0; index < demo_front_system.subsystems[0].instance_count; index++) {
        CHECK(test, is_generic(demo_front_system.subsystems[0].instances[index].module));
    }
    CHECK_EQ_U64(test, demo_front_table.endpoint_count, 1);
    CHECK_EQ_STR(test, row->path, "/mcp");
    CHECK_EQ_U64(test, row->verbs, 1u << (HTTPROUTE_POST - 1));
    CHECK_EQ_U64(test, row->serve, 1);
    CHECK_EQ_U64(test, demo_front_table.tool_count, 0);
}

static void check_stored(ctest_t *test, uint32_t received, uint32_t refused) {
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(FRONT_NUMBER, MCP_HTTP_RECEIVED), received);
    CHECK_EQ_U64(test, kit_kinds_in_file(FRONT_NUMBER, MCP_HTTP_REFUSED), refused);
    CHECK(test, kit_replays_same());
}

static void t_a_get_of_mcp_is_405_from_the_endpoint_row(ctest_t *test) {
    uint32_t client;
    CHECK(test, kit_serving(&demo_root_config));
    client = demo_root_kit_get(hostsim_now(&kit_sim), "/mcp");
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, kit_status_of(client), 405);
    CHECK(test, kit_answer_has(client, "\r\nAllow: POST\r\n"));
    CHECK_EQ_U64(test, kit_answers_in(client), 1);
    check_stored(test, 0, 1);
}

static void t_a_post_to_another_path_is_404(ctest_t *test) {
    uint32_t client;
    CHECK(test, kit_serving(&demo_root_config));
    client = demo_root_kit_post(hostsim_now(&kit_sim), "/other", "caller01", TOOLS_LIST);
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, kit_status_of(client), 404);
    CHECK_EQ_U64(test, kit_answers_in(client), 1);
    check_stored(test, 0, 1);
}

static void t_a_query_string_is_served_as_its_path(ctest_t *test) {
    uint32_t client;
    CHECK(test, kit_serving(&demo_root_config));
    client = demo_root_kit_post(hostsim_now(&kit_sim), "/mcp?debug=1", "caller01", TOOLS_LIST);
    CHECK(test, kit_quiet());
    CHECK(test, kit_answered(client, TOOLS_LIST, "", false));
    check_stored(test, 1, 0);
}

static void t_a_front_declaring_other_serves_mcp_there(ctest_t *test) {
    uint32_t served;
    uint32_t refused;
    CHECK(test, kit_serving(variant_front_root()));
    CHECK_EQ_U64(test, demo_root_kit_said("serving http://127.0.0.1:8080/other, events replayed 0"), 1);
    served = demo_root_kit_post(hostsim_now(&kit_sim), VARIANT_FRONT_PATH, "caller01", TOOLS_LIST);
    refused = demo_root_kit_post(hostsim_now(&kit_sim), "/mcp", "caller01", TOOLS_LIST);
    CHECK(test, kit_quiet());
    CHECK(test, kit_answered(served, TOOLS_LIST, "", false));
    CHECK_EQ_U64(test, kit_status_of(refused), 404);
    check_stored(test, 1, 1);
}

CTEST_SUITE("endpoint", {"front_holds_only_declarations", t_front_holds_only_declarations},
            {"a_get_of_mcp_is_405_from_the_endpoint_row", t_a_get_of_mcp_is_405_from_the_endpoint_row},
            {"a_post_to_another_path_is_404", t_a_post_to_another_path_is_404},
            {"a_query_string_is_served_as_its_path", t_a_query_string_is_served_as_its_path},
            {"a_front_declaring_other_serves_mcp_there", t_a_front_declaring_other_serves_mcp_there})
