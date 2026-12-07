#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_model.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

enum { CLUB_TOOLS = 99, CLUB_FAMILIES = 15, CLUB_SUBSYSTEMS = 15, CLUB_NAME_BYTES = 24, CLUB_SUMMARY = 150 };

static bench_record record;
static endpoints_state kept;
static char tool_name[CLUB_NAME_BYTES];
static char tool_title[CLUB_NAME_BYTES * 2];
static char family_name[CLUB_NAME_BYTES];
static char action_name[CLUB_NAME_BYTES];
static uint64_t club_bytes;

static const declare_tool alder = {.name = "alder", .title = "Al", .description = "", .schema = "{a}"};
static const declare_tool birch = {.name = "birch", .title = "Bi", .description = "", .schema = "{b}"};
static const declare_tool birch_longer = {.name = "birch", .title = "Birch tree", .description = "tall", .schema = "{bb}"};
static const declare_tool cedar = {.name = "cedar", .title = "Ce", .description = "", .schema = "{c}"};
static const declare_tool retired = {.name = "", .title = "", .description = "", .schema = ""};

static bool texts_are(const char *expected) {
    const endpoints_state *state = endpoints_bench_state();
    size_t length = strlen(expected);
    return state->texts.used == length && memcmp(state->texts.bytes, expected, length) == 0;
}

static uint8_t send_tool(uint16_t row, const declare_tool *tool) {
    if (!rows_tool(&record, rows_address(2, 1), row, tool)) return 0;
    return twin_send(&record);
}

static void t_a_replaced_row_moves_its_run_to_the_end(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_tool(0, &alder), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(1, &birch), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(2, &cedar), ENDPOINTS_ACCEPTED);
    CHECK(test, texts_are("alderAl{a}birchBi{b}cedarCe{c}"));
    CHECK_EQ_U64(test, send_tool(1, &birch_longer), ENDPOINTS_ACCEPTED);
    CHECK(test, texts_are("alderAl{a}cedarCe{c}birchBirch treetall{bb}"));
    state = endpoints_bench_state();
    CHECK_EQ_U64(test, state->menu.tools[2].name.start, 10);
    CHECK_EQ_U64(test, state->menu.tools[2].schema.start, 17);
    CHECK_EQ_U64(test, state->menu.tools[1].name.start, 20);
    CHECK_EQ_U64(test, state->menu.tools[1].description.start, 35);
    CHECK_EQ_U64(test, state->menu.list_bytes, 3 + 3 + 4);
    CHECK(test, endpoints_bench_texts_sound(state));
}

static void t_a_retired_row_removes_its_run_and_keeps_its_slot(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_tool(0, &alder), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(1, &birch), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(2, &cedar), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(0, &retired), ENDPOINTS_ACCEPTED);
    CHECK(test, texts_are("birchBi{b}cedarCe{c}"));
    state = endpoints_bench_state();
    CHECK_EQ_U64(test, state->menu.tools[0].accepted, 1);
    CHECK_EQ_U64(test, state->menu.tools[0].name.bytes, 0);
    CHECK_EQ_U64(test, state->menu.tools[0].name.start, 0);
    CHECK_EQ_U64(test, state->menu.tools[1].name.start, 0);
    CHECK_EQ_U64(test, state->menu.tool_count, 3);
    CHECK_EQ_U64(test, send_tool(3, &alder), ENDPOINTS_ACCEPTED);
    CHECK(test, texts_are("birchBi{b}cedarCe{c}alderAl{a}"));
    CHECK_EQ_U64(test, endpoints_bench_state()->menu.tools[3].name.start, 20);
}

static void t_retiring_the_last_run_lowers_used_and_zeroes_its_bytes(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_tool(0, &alder), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(1, &birch), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(1, &retired), ENDPOINTS_ACCEPTED);
    state = endpoints_bench_state();
    CHECK(test, texts_are("alderAl{a}"));
    CHECK_EQ_U64(test, (uint64_t)(state->texts.bytes[10] | state->texts.bytes[19]), 0);
    CHECK_EQ_U64(test, state->menu.list_bytes, 3);
}

static uint8_t send_club_tool(uint32_t number) {
    declare_tool tool = {.name = tool_name, .title = tool_title, .annotations = DECLARE_READ_ONLY};
    uint32_t description = 300 + number * 37 % 800;
    uint32_t schema = 100 + number * 53 % 660;
    (void)snprintf(tool_name, sizeof tool_name, "tool_%03u", (unsigned)number);
    (void)snprintf(tool_title, sizeof tool_title, "Title of tool number %u", (unsigned)number);
    tool.description = endpoints_rows_text(0, 'd', description);
    tool.schema = endpoints_rows_text(1, 's', schema);
    club_bytes += strlen(tool_name) + strlen(tool_title) + description + schema;
    if (!rows_tool(&record, rows_address((uint16_t)(1 + number % CLUB_SUBSYSTEMS / 5), (uint16_t)(1 + number % 5)),
                   (uint16_t)(number / CLUB_SUBSYSTEMS), &tool))
        return 0;
    return twin_send(&record);
}

static uint8_t send_club_action(uint32_t number) {
    declare_action action = {.family = family_name, .name = action_name, .tool = tool_name};
    (void)snprintf(family_name, sizeof family_name, "family_%02u", (unsigned)(number % CLUB_FAMILIES));
    (void)snprintf(action_name, sizeof action_name, "act_%03u", (unsigned)number);
    (void)snprintf(tool_name, sizeof tool_name, "tool_%03u", (unsigned)number);
    action.summary = endpoints_rows_text(2, 'm', 40 + number % 50);
    club_bytes += strlen(family_name) + strlen(action_name) + strlen(tool_name) + 40 + number % 50;
    if (!rows_action(&record, (uint16_t)number, &action)) return 0;
    return twin_send(&record);
}

static uint8_t send_club_family(uint32_t number) {
    declare_family family = {.name = family_name, .title = "Family", .order = (uint16_t)(CLUB_FAMILIES - number)};
    (void)snprintf(family_name, sizeof family_name, "family_%02u", (unsigned)number);
    family.summary = endpoints_rows_text(3, 'f', CLUB_SUMMARY);
    club_bytes += strlen(family_name) + 6 + CLUB_SUMMARY;
    if (!rows_family(&record, (uint16_t)number, &family)) return 0;
    return twin_send(&record);
}

static uint8_t send_club_front(void) {
    declare_server server = {.name = "invented-venue", .version = "0.2.0", .instructions = endpoints_rows_text(4, 'i', 441),
                             .service_email = "reader@example.org", .service_name = "Reader", .has_directory = 1};
    declare_endpoint endpoint = {.path = "/mcp", .verbs = 1, .serve = 1};
    club_bytes += 14 + 5 + 441 + 18 + 6;
    if (!rows_server(&record, 0, &server) || twin_send(&record) != ENDPOINTS_ACCEPTED) return 0;
    if (!rows_endpoint(&record, 0, &endpoint)) return 0;
    return twin_send(&record);
}

static bool send_club(void) {
    bool fine = true;
    club_bytes = 0;
    for (uint32_t number = 0; number < CLUB_TOOLS && fine; number++) fine = send_club_action(number) == ENDPOINTS_ACCEPTED;
    for (uint32_t number = 0; number < CLUB_TOOLS && fine; number++) fine = send_club_tool(number) == ENDPOINTS_ACCEPTED;
    for (uint32_t number = 0; number < CLUB_FAMILIES && fine; number++) fine = send_club_family(number) == ENDPOINTS_ACCEPTED;
    return fine && send_club_front() == ENDPOINTS_ACCEPTED;
}

static void t_the_club_table_at_its_size_packs_every_string(ctest_t *test) {
    const endpoints_state *state;
    CHECK(test, twin_open_front());
    CHECK(test, send_club());
    state = endpoints_bench_state();
    CHECK_EQ_U64(test, state->texts.used, club_bytes);
    CHECK(test, club_bytes > 120000 && club_bytes < 130000);
    CHECK_EQ_U64(test, state->menu.tool_count, CLUB_TOOLS);
    CHECK_EQ_U64(test, state->menu.family_count, CLUB_FAMILIES);
    CHECK_EQ_U64(test, state->menu.action_count, CLUB_TOOLS);
    CHECK(test, state->menu.list_bytes < ENDPOINTS_LIST_MAX);
    CHECK_EQ_U64(test, state->menu.generation, 2 * CLUB_TOOLS + CLUB_FAMILIES + 2);
    CHECK(test, endpoints_bench_texts_sound(state));
}

static void t_a_refold_of_the_journal_builds_the_same_bytes(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, send_club());
    CHECK_EQ_U64(test, send_tool(0, &retired), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_tool(1, &birch_longer), ENDPOINTS_ACCEPTED);
    memcpy(&kept, endpoints_bench_state(), sizeof kept);
    CHECK_EQ_I64(test, evtest_kit_refold(endpoints_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&kept, endpoints_bench_state(), sizeof kept) == 0);
    CHECK(test, model_matches(endpoints_bench_state()));
}

CTEST_SUITE("endpoints_texts",
            {"a_replaced_row_moves_its_run_to_the_end", t_a_replaced_row_moves_its_run_to_the_end},
            {"a_retired_row_removes_its_run_and_keeps_its_slot", t_a_retired_row_removes_its_run_and_keeps_its_slot},
            {"retiring_the_last_run_lowers_used_and_zeroes_its_bytes",
             t_retiring_the_last_run_lowers_used_and_zeroes_its_bytes},
            {"the_club_table_at_its_size_packs_every_string", t_the_club_table_at_its_size_packs_every_string},
            {"a_refold_of_the_journal_builds_the_same_bytes", t_a_refold_of_the_journal_builds_the_same_bytes})
