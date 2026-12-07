#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "apps/demo/root/tests/variant.h"
#include "ctest/ctest.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum { LATE_MS = 100000, FRONT_NUMBER = KIT_FRONT + 1, TALLY_NUMBER = KIT_TALLY + 1 };

static const char LATE_TEXT[] =
    "The server did not finish this call in time. Whether it took effect is unknown; check before trying again.";

static void t_a_refused_tally_step_is_answered_with_the_internal_failure_text(ctest_t *test) {
    const char *arguments = "\"counter\":62,\"amount\":1";
    uint32_t client;
    CHECK(test, kit_serving(variant_tally_root()));
    client = kit_tool(hostsim_now(&kit_sim), "add", arguments);
    CHECK(test, kit_quiet());
    CHECK(test, kit_answered(client, kit_tool_body("add", arguments), NULL, true));
    CHECK_EQ_I64(test, kit_total(62), 0);
    hostsim_advance(&kit_sim, LATE_MS + 5000);
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, kit_answers_in(client), 1);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(TALLY_NUMBER, EV_KIND_STEP_REFUSED), 1);
    CHECK_EQ_U64(test, kit_kinds_in_file(FRONT_NUMBER, EV_KIND_STEP_REFUSED), 1);
    CHECK(test, kit_replays_same());
}

static void t_a_call_tally_never_answers_ends_at_100_seconds(ctest_t *test) {
    uint32_t client;
    uint64_t asked;
    CHECK(test, kit_serving(variant_tally_root()));
    asked = hostsim_now(&kit_sim);
    client = kit_tool(asked, "show", "\"counter\":63");
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, 2000), HOSTSIM_RUNNING);
    hostsim_advance(&kit_sim, asked + LATE_MS - 4000 - hostsim_now(&kit_sim));
    CHECK_EQ_I64(test, hostsim_run_for(&kit_sim, 2000), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_answer_of(&kit_sim, client).len, 0);
    hostsim_advance(&kit_sim, 5000);
    CHECK(test, kit_quiet());
    CHECK(test, kit_answered(client, kit_tool_body("show", "\"counter\":63"), LATE_TEXT, true));
    CHECK(test, hostsim_client_of(&kit_sim, client)->closed_ms - asked >= LATE_MS);
    hostsim_advance(&kit_sim, 10000);
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, kit_answers_in(client), 1);
    CHECK(test, kit_stopped());
    CHECK(test, kit_replays_same());
}

static void t_a_refused_front_step_on_http_refused_gets_a_bare_500(ctest_t *test) {
    uint32_t client;
    CHECK(test, kit_serving(variant_refusing_front_root()));
    client = demo_root_kit_get(hostsim_now(&kit_sim), "/mcp");
    CHECK(test, kit_quiet());
    CHECK_EQ_U64(test, kit_status_of(client), 500);
    CHECK_EQ_U64(test, kit_answers_in(client), 1);
    CHECK(test, kit_stopped());
    CHECK_EQ_U64(test, kit_kinds_in_file(FRONT_NUMBER, MCP_HTTP_REFUSED), 1);
    CHECK_EQ_U64(test, kit_kinds_in_file(FRONT_NUMBER, EV_KIND_STEP_REFUSED), 1);
    CHECK(test, kit_replays_same());
}

CTEST_SUITE("variant",
            {"a_refused_tally_step_is_answered_with_the_internal_failure_text",
             t_a_refused_tally_step_is_answered_with_the_internal_failure_text},
            {"a_call_tally_never_answers_ends_at_100_seconds", t_a_call_tally_never_answers_ends_at_100_seconds},
            {"a_refused_front_step_on_http_refused_gets_a_bare_500",
             t_a_refused_front_step_on_http_refused_gets_a_bare_500})
