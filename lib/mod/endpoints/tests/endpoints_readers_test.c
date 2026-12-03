#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/endpoints/tests/endpoints_bench.h"
#include "lib/mod/endpoints/tests/endpoints_rows.h"
#include "lib/mod/endpoints/tests/endpoints_twin.h"

enum { LIST_BYTES = 1024, VERB_POST = 1 << (HTTPROUTE_POST - 1), VERB_GET = 1 << (HTTPROUTE_GET - 1) };

static bench_record record;
static httproute_row space[ENDPOINTS_ROWS_MAX];
static httproute_table route;
static char listing[LIST_BYTES];
static size_t listing_used;

static const declare_endpoint mcp_path = {.path = "/mcp", .verbs = VERB_POST, .serve = 1};
static const declare_endpoint hooks_path = {.path = "/hooks", .verbs = VERB_POST | VERB_GET, .serve = 1, .order = 3};
static const declare_endpoint api_path = {.path = "/api", .verbs = VERB_POST, .serve = 1};

static uint8_t send_endpoint(uint16_t row, const declare_endpoint *endpoint) {
    if (!rows_endpoint(&record, row, endpoint)) return 0;
    return twin_send(&record);
}

static httproute_rc match(const char *path, uint8_t verb, uint16_t *found) {
    if (!endpoints_route_table(&endpoints_bench_state()->rows, space, &route)) return (httproute_rc)99;
    return httproute_match(&route, core_str_from_cstr(path), verb, found);
}

static void t_routes_follow_the_rows_after_every_change(ctest_t *test) {
    uint16_t found = 0;
    CHECK(test, twin_open_front());
    CHECK_EQ_I64(test, match("/mcp", HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, send_endpoint(0, &mcp_path), ENDPOINTS_ACCEPTED);
    CHECK_EQ_I64(test, match("/mcp", HTTPROUTE_POST, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 0);
    CHECK_EQ_I64(test, match("/mcp", HTTPROUTE_GET, &found), HTTPROUTE_NO_VERB);
    CHECK_EQ_I64(test, match("/other", HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, send_endpoint(3, &hooks_path), ENDPOINTS_ACCEPTED);
    CHECK_EQ_I64(test, match("/hooks", HTTPROUTE_GET, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 3);
    CHECK_EQ_U64(test, route.count, 4);
    CHECK_EQ_I64(test, match("", HTTPROUTE_GET, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, send_endpoint(5, &mcp_path), ENDPOINTS_NAME_TAKEN);
    CHECK_EQ_I64(test, match("/mcp", HTTPROUTE_POST, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 0);
    CHECK_EQ_U64(test, route.count, 4);
}

static void t_a_replaced_endpoint_stops_serving_its_old_path(ctest_t *test) {
    uint16_t found = 0;
    CHECK(test, twin_open_front());
    CHECK_EQ_U64(test, send_endpoint(0, &mcp_path), ENDPOINTS_ACCEPTED);
    CHECK_EQ_U64(test, send_endpoint(0, &api_path), ENDPOINTS_ACCEPTED);
    CHECK_EQ_I64(test, match("/mcp", HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_I64(test, match("/api", HTTPROUTE_POST, &found), HTTPROUTE_SERVE);
    CHECK_EQ_U64(test, found, 0);
    CHECK(test, rows_endpoint(&record, 1, &mcp_path));
    record.row.address = rows_address(2, 1);
    CHECK_EQ_U64(test, twin_send(&record), ENDPOINTS_NOT_FRONT);
    CHECK_EQ_I64(test, match("/mcp", HTTPROUTE_POST, &found), HTTPROUTE_NO_PATH);
    CHECK_EQ_U64(test, route.count, 1);
}

static const declare_family families[] = {
    {.name = "plants", .title = "Plants", .summary = "Plants.", .order = 2},
    {.name = "lamps", .title = "Lamps", .summary = "Lamps.", .order = 1},
    {.name = "ponds", .title = "Ponds", .summary = "Ponds.", .order = 3},
    {.name = "sheds", .title = "Sheds", .summary = "Sheds.", .order = 1},
};

static const declare_action actions[] = {
    {.family = "plants", .name = "water", .summary = "W.", .tool = "water_plant"},
    {.family = "lamps", .name = "switch", .summary = "S.", .tool = "switch_lamp"},
    {.family = "plants", .name = "trim", .summary = "T.", .tool = "trim_plant"},
    {.family = "ponds", .name = "fill", .summary = "F.", .tool = "fill_pond"},
    {.family = "lamps", .name = "dim", .summary = "D.", .tool = "dim_lamp"},
    {.family = "sheds", .name = "lock", .summary = "L.", .tool = "lock_shed"},
};

static const char *const tool_names[] = {"dim_lamp", "trim_plant", "water_plant", "switch_lamp", "lock_shed"};

static bool send_garden(void) {
    bool fine = true;
    for (uint16_t index = 0; index < 5 && fine; index++) {
        declare_tool tool = {.name = tool_names[index], .title = "T", .description = "D", .schema = "{}"};
        fine = rows_tool(&record, rows_address((uint16_t)(1 + index % 2), 1), index, &tool) &&
               twin_send(&record) == ENDPOINTS_ACCEPTED;
    }
    for (uint16_t index = 0; index < 6 && fine; index++) {
        fine = rows_action(&record, (uint16_t)(5 - index), &actions[5 - index]) && twin_send(&record) == ENDPOINTS_ACCEPTED;
    }
    for (uint16_t index = 0; index < 4 && fine; index++) {
        fine = rows_family(&record, (uint16_t)(3 - index), &families[3 - index]) && twin_send(&record) == ENDPOINTS_ACCEPTED;
    }
    return fine;
}

static core_str_t text_at(endpoints_text span) {
    const endpoints_texts *texts = &endpoints_bench_state()->texts;
    if (span.bytes == 0 || span.start > texts->used || span.bytes > texts->used - span.start) return (core_str_t){NULL, 0};
    return (core_str_t){texts->bytes + span.start, span.bytes};
}

static void put(core_str_t text) {
    if (text.len > LIST_BYTES - 1 - listing_used) return;
    memcpy(listing + listing_used, text.ptr, text.len);
    listing_used += text.len;
    listing[listing_used] = '\0';
}

static bool tool_accepted(core_str_t name) {
    const endpoints_menu *menu = &endpoints_bench_state()->menu;
    for (uint16_t slot = 0; slot < menu->tool_count && slot < ENDPOINTS_TOOLS_MAX; slot++) {
        if (menu->tools[slot].accepted && core_str_eq(text_at(menu->tools[slot].name), name)) return true;
    }
    return false;
}

static bool family_before(const endpoints_family *first, const endpoints_family *second) {
    return first->order < second->order || (first->order == second->order && first->row < second->row);
}

static void render_family(const endpoints_family *family) {
    const endpoints_menu *menu = &endpoints_bench_state()->menu;
    size_t start = listing_used;
    uint16_t served = 0;
    put(text_at(family->name));
    put(core_str_from_cstr(":"));
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) {
        const endpoints_action *action = &menu->actions[slot];
        if (!action->accepted || !core_str_eq(text_at(action->family), text_at(family->name))) continue;
        if (!tool_accepted(text_at(action->tool))) continue;
        served++;
        put(core_str_from_cstr(" "));
        put(text_at(action->name));
        put(core_str_from_cstr("="));
        put(text_at(action->tool));
    }
    put(core_str_from_cstr(";"));
    if (served == 0) listing_used = start;
    listing[listing_used] = '\0';
}

static void render_listing(void) {
    const endpoints_menu *menu = &endpoints_bench_state()->menu;
    bool done[ENDPOINTS_FAMILIES_MAX] = {false};
    listing_used = 0;
    listing[0] = '\0';
    for (uint16_t round = 0; round < ENDPOINTS_FAMILIES_MAX; round++) {
        int best = -1;
        for (int slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) {
            if (done[slot] || !menu->families[slot].accepted) continue;
            if (best < 0 || family_before(&menu->families[slot], &menu->families[best])) best = slot;
        }
        if (best < 0) return;
        done[best] = true;
        render_family(&menu->families[best]);
    }
}

static void t_the_tool_list_renders_in_family_order_from_the_state(ctest_t *test) {
    CHECK(test, twin_open_front());
    CHECK(test, send_garden());
    render_listing();
    CHECK_EQ_STR(test, listing,
                 "lamps: switch=switch_lamp dim=dim_lamp;sheds: lock=lock_shed;plants: water=water_plant trim=trim_plant;");
}

static void t_the_strings_at_each_span_are_the_declared_strings(ctest_t *test) {
    const endpoints_menu *menu;
    CHECK(test, twin_open_front());
    CHECK(test, send_garden());
    menu = &endpoints_bench_state()->menu;
    for (uint16_t slot = 0; slot < 5; slot++) {
        CHECK(test, core_str_eq(text_at(menu->tools[slot].name), core_str_from_cstr(tool_names[slot])));
        CHECK(test, core_str_eq(text_at(menu->tools[slot].schema), core_str_from_cstr("{}")));
    }
    for (uint16_t slot = 0; slot < 6; slot++) {
        CHECK(test, core_str_eq(text_at(menu->actions[slot].name), core_str_from_cstr(actions[slot].name)));
        CHECK(test, core_str_eq(text_at(menu->actions[slot].family), core_str_from_cstr(actions[slot].family)));
    }
    CHECK(test, endpoints_bench_texts_sound(endpoints_bench_state()));
}

CTEST_SUITE("endpoints_readers",
            {"routes_follow_the_rows_after_every_change", t_routes_follow_the_rows_after_every_change},
            {"a_replaced_endpoint_stops_serving_its_old_path", t_a_replaced_endpoint_stops_serving_its_old_path},
            {"the_tool_list_renders_in_family_order_from_the_state", t_the_tool_list_renders_in_family_order_from_the_state},
            {"the_strings_at_each_span_are_the_declared_strings", t_the_strings_at_each_span_are_the_declared_strings})
