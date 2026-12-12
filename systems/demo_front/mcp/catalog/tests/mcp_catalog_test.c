#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {MCP_CLOCK_TICK, 4096, &clock_tick_entry}, {MCP_IO_LINE, 4097, &io_line_entry},
    {MCP_IO_BLOB_PART, 4098, &io_blob_part_entry}, {MCP_IO_BLOB_CLOSE, 4099, &io_blob_close_entry},
    {MCP_IO_BLOB_STORED, 4100, &io_blob_stored_entry}, {MCP_HTTP_RECEIVED, 4101, &http_received_entry},
    {MCP_HTTP_REFUSED, 4102, &http_refused_entry}, {MCP_HTTP_CLOSED, 4103, &http_closed_entry},
    {MCP_HTTP_SEND, 4104, &http_send_entry}, {MCP_CALL_REQUEST_1, 4105, &call_request_1_entry},
    {MCP_CALL_REQUEST_2, 4106, &call_request_2_entry}, {MCP_CALL_REQUEST_3, 4107, &call_request_3_entry},
    {MCP_CALL_REQUEST_4, 4108, &call_request_4_entry}, {MCP_CALL_REQUEST_5, 4109, &call_request_5_entry},
    {MCP_CALL_REQUEST_6, 4110, &call_request_6_entry}, {MCP_CALL_REQUEST_7, 4111, &call_request_7_entry},
    {MCP_CALL_REQUEST_8, 4112, &call_request_8_entry}, {MCP_CALL_REQUEST_9, 4113, &call_request_9_entry},
    {MCP_CALL_REQUEST_10, 4114, &call_request_10_entry}, {MCP_CALL_REQUEST_11, 4115, &call_request_11_entry},
    {MCP_CALL_REQUEST_12, 4116, &call_request_12_entry}, {MCP_CALL_REQUEST_13, 4117, &call_request_13_entry},
    {MCP_CALL_REQUEST_14, 4118, &call_request_14_entry}, {MCP_CALL_REQUEST_15, 4119, &call_request_15_entry},
    {MCP_CALL_REQUEST_16, 4120, &call_request_16_entry}, {MCP_CALL_ASKED, 4121, &call_asked_entry},
    {MCP_CALL_REPLY, 4122, &call_reply_entry}, {MCP_DECLARE_ROW, 4123, &declare_row_entry},
    {MCP_ENDPOINTS_VERDICT, 4124, &endpoints_verdict_entry}, {MCP_CALLER_ASK, 4125, &caller_ask_entry},
    {MCP_CALLER_KNOWN, 4126, &caller_known_entry}, {MCP_CALLER_GONE, 4127, &caller_gone_entry},
    {MCP_CALLER_REFUSED, 4128, &caller_refused_entry}, {MCP_MCPSERVE_PENDING, 4129, &mcpserve_pending_entry},
    {MCP_MCPSERVE_RESUMED, 4130, &mcpserve_resumed_entry}, {MCP_SIGNIN_ISSUER, 4131, &signin_issuer_entry},
    {MCP_SIGNIN_KEYS_WANTED, 4132, &signin_keys_wanted_entry}, {MCP_SIGNIN_FETCH_NOW, 4133, &signin_fetch_now_entry},
    {MCP_SIGNIN_FETCH_STATUS, 4134, &signin_fetch_status_entry}, {MCP_SIGNIN_KEYS_FETCHED, 4135, &signin_keys_fetched_entry},
    {MCP_OUTCALL_WANT, 4136, &outcall_want_entry}, {MCP_OUTCALL_GO, 4137, &outcall_go_entry},
    {MCP_OUTCALL_RESULT, 4138, &outcall_result_entry}, {MCP_OUTCALL_DONE, 4139, &outcall_done_entry},
    {MCP_OUTCALL_REQUEST, 4140, &outcall_request_entry}, {MCP_OUTCALL_ANSWERED, 4141, &outcall_answered_entry},
    {MCP_CLOCK_WAKE, 4142, &clock_wake_entry}, {MCP_SIGNIN_HOLD, 4143, &signin_hold_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= mcp_lock_len; position++) {
        bool starts_line = position == 0 || mcp_lock[position - 1] == '\n';
        if (starts_line && memcmp(mcp_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_demo_front_mcp_in_scope_one_with_ten_libraries(ctest_t *test) {
    CHECK_EQ_STR(test, demo_mcp_catalog.name, "demo_front.mcp");
    CHECK_EQ_U64(test, demo_mcp_catalog.scope, 1);
    CHECK_EQ_U64(test, demo_mcp_catalog.entry_count, 48);
    CHECK_EQ_U64(test, demo_mcp_catalog.library_count, 10);
    CHECK_EQ_U64(test, MCP_ENTRY_COUNT, 48);
    CHECK_EQ_U64(test, MCP_LIBRARY_COUNT, 10);
}

static void t_libraries_are_listed_in_the_order_the_design_gives(ctest_t *test) {
    const ev_catalog *const order[] = {&clock_library, &io_library, &http_library, &call_library, &declare_library,
                                       &endpoints_library, &caller_library, &mcpserve_library, &signin_library, &outcall_library};
    for (size_t index = 0; index < 10; index++) CHECK(test, demo_mcp_catalog.libraries[index] == order[index]);
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    CHECK_EQ_U64(test, EXPECTED_COUNT, 48);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 4096 + index);
    }
}

static void t_every_kind_resolves_to_the_library_entry_itself(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        CHECK(test, evcat_entry(&demo_mcp_catalog, expected[index].kind) == expected[index].entry);
}

static void t_every_library_entry_is_listed_exactly_once(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        size_t listed = 0;
        for (size_t other = 0; other < demo_mcp_catalog.entry_count; other++)
            if (demo_mcp_catalog.entries[other] == expected[index].entry) listed++;
        CHECK_EQ_U64(test, listed, 1);
        CHECK(test, demo_mcp_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
}

static void t_the_catalog_passes_every_evcat_check(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&demo_mcp_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_the_kinds_stay_within_the_limits_of_the_scope(ctest_t *test) {
    CHECK(test, demo_mcp_catalog.entry_count <= EV_SCOPE_KINDS);
    CHECK(test, demo_mcp_catalog.entry_count <= EV_MAX_ENTRIES);
    CHECK_EQ_U64(test, EV_SCOPE_KINDS, 4096);
    CHECK_EQ_U64(test, EV_MAX_LIBRARIES, 16);
    CHECK(test, demo_mcp_catalog.library_count <= EV_MAX_LIBRARIES);
    CHECK(test, MCP_SIGNIN_HOLD < (MCP_SCOPE + 1) * EV_SCOPE_KINDS);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&demo_mcp_catalog, MCP_SIGNIN_HOLD + 1) == NULL);
    CHECK(test, evcat_entry(&demo_mcp_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&demo_mcp_catalog, 2 * EV_SCOPE_KINDS) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 demo_front.mcp 1\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_forty_eight_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 48 f63654c1613b63f920a79aa0259d4e3ff3992c5c29d1168dda116a33c1459c30\n"), 1);
    CHECK(test, evcat_head(&demo_mcp_catalog, 48, head));
    CHECK(test, !evcat_head(&demo_mcp_catalog, 49, head));
}

CTEST_SUITE("mcp_catalog",
            {"catalog_is_demo_front_mcp_in_scope_one_with_ten_libraries",
             t_catalog_is_demo_front_mcp_in_scope_one_with_ten_libraries},
            {"libraries_are_listed_in_the_order_the_design_gives", t_libraries_are_listed_in_the_order_the_design_gives},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"every_kind_resolves_to_the_library_entry_itself", t_every_kind_resolves_to_the_library_entry_itself},
            {"every_library_entry_is_listed_exactly_once", t_every_library_entry_is_listed_exactly_once},
            {"no_two_kinds_collide", t_no_two_kinds_collide},
            {"the_catalog_passes_every_evcat_check", t_the_catalog_passes_every_evcat_check},
            {"the_kinds_stay_within_the_limits_of_the_scope", t_the_kinds_stay_within_the_limits_of_the_scope},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_forty_eight_hashes", t_lock_ends_with_the_head_of_forty_eight_hashes})
