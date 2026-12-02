#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { LONG_TEXT = 40000 };

static char long_text[LONG_TEXT];

static mcpwrap_reply reply_for(uint16_t family, uint16_t action, const char *identity, const char *text) {
    mcpwrap_reply reply;
    memset(&reply, 0, sizeof reply);
    reply.headers = wrapkit_in(NULL, NULL, NULL, NULL);
    reply.id_text = core_str_from_cstr(identity);
    reply.family = family;
    reply.action = action;
    reply.text = core_str_from_cstr(text);
    return reply;
}

static bool answered(const mcpwrap_reply *reply, wrapkit_scratch **used) {
    wrapkit_section_sizes();
    *used = wrapkit_fresh_scratch();
    return mcpwrap_answer(wrapkit_view(), reply, &(*used)->out);
}

static bool body_is(const wrapkit_scratch *used, const char *want) {
    return core_str_eq(core_buf_str(&used->body), core_str_from_cstr(want));
}

static void check_refused(ctest_t *test, const mcpwrap_reply *reply) {
    wrapkit_scratch *used = NULL;
    CHECK(test, !answered(reply, &used));
    CHECK_EQ_U64(test, used->out.status.status, 500);
    CHECK(test, !used->out.status.has_body);
    CHECK_EQ_U64(test, core_buf_len(&used->body), 0);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static void t_the_reply_text_becomes_the_tool_result(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 0, "7", "Added.");
    wrapkit_scratch *used = NULL;
    CHECK(test, answered(&reply, &used));
    CHECK(test, body_is(used, "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"Added.\"}],"
                              "\"isError\":false}}"));
    CHECK_EQ_U64(test, used->out.status.status, 200);
    CHECK(test, used->out.status.has_body);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static void t_a_reply_marked_as_an_error_is_a_tool_error(ctest_t *test) {
    mcpwrap_reply reply = reply_for(1, 1, "\"c\\u00e9\"", "date is required\n");
    wrapkit_scratch *used = NULL;
    reply.is_error = 1;
    CHECK(test, answered(&reply, &used));
    CHECK(test, body_is(used, "{\"jsonrpc\":\"2.0\",\"id\":\"c\xc3\xa9\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
                              "\"date is required\\u000a\"}],\"isError\":true}}"));
}

static void t_a_modern_reply_carries_the_result_type(ctest_t *test) {
    mcpwrap_reply reply = reply_for(2, 2, "13", "Synced.");
    wrapkit_scratch *used = NULL;
    reply.headers = wrapkit_in("2026-07-28", "tools/call", "=?base64?c3luYw==?=", NULL);
    CHECK(test, answered(&reply, &used));
    CHECK(test, body_is(used, "{\"jsonrpc\":\"2.0\",\"id\":13,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"Synced.\"}],"
                              "\"isError\":false,\"resultType\":\"complete\"}}"));
}

static void t_a_failed_reply_gets_todays_internal_failure(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 2, "-0", "ignored");
    wrapkit_scratch *used = NULL;
    reply.failed = 1;
    CHECK(test, answered(&reply, &used));
    CHECK(test, body_is(used, "{\"jsonrpc\":\"2.0\",\"id\":0,\"error\":{\"code\":-32603,\"message\":\"Internal error\"}}"));
    CHECK_EQ_U64(test, used->out.status.status, 500);
    CHECK(test, used->out.status.has_body);
}

static void t_a_text_too_long_or_not_utf8_gets_todays_internal_failure(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 0, "8", "bad \xc3 text");
    wrapkit_scratch *used = NULL;
    CHECK(test, answered(&reply, &used));
    CHECK(test, body_is(used, "{\"jsonrpc\":\"2.0\",\"id\":8,\"error\":{\"code\":-32603,\"message\":\"Internal error\"}}"));
    memset(long_text, 'a', sizeof long_text);
    reply.text = (core_str_t){long_text, WRAPKIT_TEXT};
    CHECK(test, answered(&reply, &used));
    CHECK_EQ_U64(test, used->out.status.status, 500);
    reply.text = (core_str_t){long_text, WRAPKIT_TEXT - 1u};
    CHECK(test, answered(&reply, &used));
    CHECK_EQ_U64(test, used->out.status.status, 200);
}

static void t_every_family_and_action_is_answered_in_every_served_version(ctest_t *test) {
    static const char *const versions[] = {NULL, "2025-03-26", "2025-06-18", "2025-11-25", "2026-07-28"};
    static const char *const names[] = {"people", "calendar", "sync"};
    static const uint16_t actions[] = {3, 2, 3};
    wrapkit_scratch *used = NULL;
    for (size_t version = 0; version < 5; version++) {
        for (uint16_t family = 0; family < 3; family++) {
            for (uint16_t action = 0; action < actions[family]; action++) {
                mcpwrap_reply reply = reply_for(family, action, "\"v\"", "ok");
                reply.headers = wrapkit_in(versions[version], version == 4 ? "tools/call" : NULL, names[family], NULL);
                CHECK(test, answered(&reply, &used));
                CHECK_EQ_U64(test, used->out.status.status, 200);
            }
        }
    }
}

static void t_a_family_or_action_outside_the_view_is_refused(ctest_t *test) {
    mcpwrap_reply reply = reply_for(3, 0, "1", "ok");
    check_refused(test, &reply);
    reply = reply_for(1, 2, "1", "ok");
    check_refused(test, &reply);
    reply = reply_for(UINT16_MAX, UINT16_MAX, "1", "ok");
    check_refused(test, &reply);
}

static void t_an_id_that_is_not_one_string_or_integer_is_refused(ctest_t *test) {
    static const char *const ids[] = {"", "null", "true", "[1]", "{}", "1,\"method\":\"ping\"", "\"a\" \"b\"", "1.5",
                                      "\"\xff\""};
    for (size_t index = 0; index < sizeof ids / sizeof ids[0]; index++) {
        mcpwrap_reply reply = reply_for(0, 0, ids[index], "ok");
        check_refused(test, &reply);
    }
}

static void t_headers_that_no_longer_name_the_family_are_refused(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 0, "1", "ok");
    reply.headers = wrapkit_in("2026-07-28", "tools/call", "calendar", NULL);
    check_refused(test, &reply);
    reply.headers = wrapkit_in("2026-07-28", "tools/list", "people", NULL);
    check_refused(test, &reply);
    reply.headers = wrapkit_in("1999-01-01", NULL, NULL, NULL);
    check_refused(test, &reply);
}

static void t_answer_refuses_missing_or_used_buffers(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 0, "1", "ok");
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    CHECK(test, !mcpwrap_answer(NULL, &reply, &used->out));
    CHECK(test, !mcpwrap_answer(wrapkit_view(), NULL, &used->out));
    CHECK(test, !mcpwrap_answer(wrapkit_view(), &reply, NULL));
    for (size_t index = 0; index < 3; index++) {
        core_buf_t *buffers[3] = {NULL, NULL, NULL};
        used = wrapkit_fresh_scratch();
        buffers[0] = &used->text;
        buffers[1] = &used->body;
        buffers[2] = &used->args;
        core_buf_put_char(buffers[index], 'x');
        CHECK(test, !mcpwrap_answer(wrapkit_view(), &reply, &used->out));
        CHECK_EQ_U64(test, used->out.status.status, 500);
    }
    reply.text = (core_str_t){NULL, 3};
    check_refused(test, &reply);
}

static void t_answer_needs_no_id_buffer(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 0, "1", "ok");
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    used->out.id_text = NULL;
    CHECK(test, mcpwrap_answer(wrapkit_view(), &reply, &used->out));
    CHECK_EQ_U64(test, used->out.status.status, 200);
}

static void t_an_args_buffer_too_small_for_the_request_is_refused(ctest_t *test) {
    char small[32];
    mcpwrap_reply reply = reply_for(0, 0, "1", "ok");
    wrapkit_scratch *used = wrapkit_fresh_scratch();
    CHECK(test, core_buf_init(&used->args, small, sizeof small));
    CHECK(test, !mcpwrap_answer(wrapkit_view(), &reply, &used->out));
    CHECK_EQ_U64(test, used->out.status.status, 500);
    CHECK_EQ_U64(test, core_arena_used(&used->arena), 0);
}

static const char plain_request[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":\"add\"}}}";
static const char meta_request[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"people\",\"arguments\":{\"action\":\"add\"},"
    "\"_meta\":{\"io.modelcontextprotocol/protocolVersion\":\"2026-07-28\",\"io.modelcontextprotocol/clientCapabilities\":{}}}}";

static bool built_request_is(const char *version, const char *method, const char *want) {
    mcpwrap_reply reply = reply_for(0, 0, "1", "ok");
    wrapkit_scratch *used = NULL;
    reply.headers = wrapkit_in(version, method, "people", NULL);
    return answered(&reply, &used) && core_str_eq(core_buf_str(&used->args), core_str_from_cstr(want));
}

static void t_the_built_request_carries_meta_only_for_a_modern_version(ctest_t *test) {
    static const char *const legacy[] = {"2025-11-25", "2025-06-18", "2025-03-26"};
    CHECK(test, built_request_is(NULL, NULL, plain_request));
    for (size_t index = 0; index < 3; index++) {
        CHECK(test, built_request_is(legacy[index], NULL, plain_request));
        CHECK(test, built_request_is(legacy[index], "tools/call", plain_request));
    }
    CHECK(test, built_request_is("2026-07-28", "tools/call", meta_request));
}

static void t_a_version_neither_legacy_nor_served_gets_meta_and_is_refused(ctest_t *test) {
    mcpwrap_reply reply = reply_for(0, 0, "1", "ok");
    wrapkit_scratch *used = NULL;
    reply.headers = wrapkit_in("1999-01-01", "tools/call", "people", NULL);
    CHECK(test, !answered(&reply, &used));
    CHECK(test, core_str_find(core_buf_str(&used->args), core_str_from_cstr("\"_meta\":{\"io.modelcontextprotocol/"
                                                                             "protocolVersion\":\"1999-01-01\"")) != CORE_NPOS);
    reply.headers = wrapkit_in("", "tools/call", "people", NULL);
    CHECK(test, !answered(&reply, &used));
    CHECK(test, core_str_find(core_buf_str(&used->args), core_str_from_cstr("protocolVersion\":\"\",")) != CORE_NPOS);
}

CTEST_SUITE("mcpwrap_answer", {"the_reply_text_becomes_the_tool_result", t_the_reply_text_becomes_the_tool_result},
            {"a_reply_marked_as_an_error_is_a_tool_error", t_a_reply_marked_as_an_error_is_a_tool_error},
            {"a_modern_reply_carries_the_result_type", t_a_modern_reply_carries_the_result_type},
            {"a_failed_reply_gets_todays_internal_failure", t_a_failed_reply_gets_todays_internal_failure},
            {"a_text_too_long_or_not_utf8_gets_todays_internal_failure",
             t_a_text_too_long_or_not_utf8_gets_todays_internal_failure},
            {"every_family_and_action_is_answered_in_every_served_version",
             t_every_family_and_action_is_answered_in_every_served_version},
            {"a_family_or_action_outside_the_view_is_refused", t_a_family_or_action_outside_the_view_is_refused},
            {"an_id_that_is_not_one_string_or_integer_is_refused", t_an_id_that_is_not_one_string_or_integer_is_refused},
            {"headers_that_no_longer_name_the_family_are_refused", t_headers_that_no_longer_name_the_family_are_refused},
            {"answer_refuses_missing_or_used_buffers", t_answer_refuses_missing_or_used_buffers},
            {"answer_needs_no_id_buffer", t_answer_needs_no_id_buffer},
            {"an_args_buffer_too_small_for_the_request_is_refused", t_an_args_buffer_too_small_for_the_request_is_refused},
            {"the_built_request_carries_meta_only_for_a_modern_version",
             t_the_built_request_carries_meta_only_for_a_modern_version},
            {"a_version_neither_legacy_nor_served_gets_meta_and_is_refused",
             t_a_version_neither_legacy_nor_served_gets_meta_and_is_refused})
