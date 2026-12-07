#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { PARSE_BYTES = 1 << 18, BODY_BYTES = 8192, DEPTH_MOST = 64, ARGUMENTS_DEPTH = 3 };

typedef struct frame {
    const json_value_t *left;
    const json_value_t *right;
    size_t next;
} frame;

static _Alignas(64) unsigned char parse_memory[PARSE_BYTES];
static core_arena_t parse_arena;
static char body_storage[BODY_BYTES];
static char members_storage[BODY_BYTES];

static const char call_head[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"sync\",\"arguments\":{";

static const char *call_with(const char *before, const char *after) {
    core_buf_t body;
    if (!core_buf_init(&body, body_storage, sizeof body_storage)) {
        return "";
    }
    core_buf_put_str(&body, core_str_from_cstr(call_head));
    core_buf_put_str(&body, core_str_from_cstr(before));
    core_buf_put_str(&body, core_str_from_cstr(before[0] == '\0' ? "\"action\":\"run\"" : ",\"action\":\"run\""));
    core_buf_put_str(&body, core_str_from_cstr(after[0] == '\0' ? "" : ","));
    core_buf_put_str(&body, core_str_from_cstr(after));
    core_buf_put_str(&body, core_str_from_cstr("}}}"));
    return core_buf_overflow(&body) ? "" : body_storage;
}

static wrapkit_scratch *routed_call(ctest_t *test, const char *body) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, body);
    wrapkit_scratch *used = NULL;
    wrapkit_section_sizes();
    used = wrapkit_fresh_scratch();
    CHECK_EQ_U64(test, mcpwrap_route(wrapkit_view(), &request, &used->out), MCPWRAP_CALL);
    return used;
}

static const json_value_t *parsed(core_str_t text) {
    const json_value_t *root = NULL;
    if (json_parse(&parse_arena, text, NULL, &root, NULL) != JSON_OK) {
        return NULL;
    }
    return root;
}

static core_str_t scalar_text(const json_value_t *value) {
    core_str_t text = {NULL, 0};
    bool flag = false;
    if (json_get_str(value, &text) || json_number_text(value, &text)) {
        return text;
    }
    if (json_get_bool(value, &flag)) {
        return core_str_from_cstr(flag ? "true" : "false");
    }
    return text;
}

static bool same_node(const json_value_t *left, const json_value_t *right) {
    if (left == NULL || right == NULL || json_type(left) != json_type(right) || json_len(left) != json_len(right)) {
        return false;
    }
    return core_str_eq(scalar_text(left), scalar_text(right));
}

static bool same_value(const json_value_t *left, const json_value_t *right) {
    static frame stack[DEPTH_MOST];
    size_t depth = 1;
    if (!same_node(left, right)) {
        return false;
    }
    stack[0] = (frame){left, right, 0};
    while (depth > 0) {
        frame *top = &stack[depth - 1u];
        size_t index = top->next++;
        if (index >= json_len(top->left)) {
            depth--;
            continue;
        }
        const json_value_t *left_child = json_at(top->left, index);
        const json_value_t *right_child = json_at(top->right, index);
        if (!core_str_eq(json_key_at(top->left, index), json_key_at(top->right, index)) ||
            !same_node(left_child, right_child) || (json_len(left_child) > 0 && depth == DEPTH_MOST)) {
            return false;
        }
        if (json_len(left_child) > 0) {
            stack[depth++] = (frame){left_child, right_child, 0};
        }
    }
    return true;
}

static bool handed_on_equals_sent(ctest_t *test, const char *before, const char *after) {
    wrapkit_scratch *used = routed_call(test, call_with(before, after));
    core_buf_t members;
    if (!core_arena_init(&parse_arena, parse_memory, sizeof parse_memory) ||
        !core_buf_init(&members, members_storage, sizeof members_storage)) {
        return false;
    }
    core_buf_put_str(&members, core_str_from_cstr("{"));
    core_buf_put_str(&members, core_str_from_cstr(before));
    core_buf_put_str(&members, core_str_from_cstr(before[0] != '\0' && after[0] != '\0' ? "," : ""));
    core_buf_put_str(&members, core_str_from_cstr(after));
    core_buf_put_str(&members, core_str_from_cstr("}"));
    return same_value(parsed(core_buf_str(&members)), parsed(core_buf_str(&used->args)));
}

static bool handed_on_bytes_are(ctest_t *test, const char *before, const char *want) {
    wrapkit_scratch *used = routed_call(test, call_with(before, ""));
    return core_str_eq(core_buf_str(&used->args), core_str_from_cstr(want));
}

static const char every_type[] = "\"s\":\"text\",\"i\":-12,\"z\":-0,\"f\":1.50,\"e\":1E+2,\"g\":-12.5e-3,"
                                 "\"big\":18446744073709551616123,\"t\":true,\"u\":false,\"n\":null,"
                                 "\"a\":[1,\"x\",false,[],{}],\"o\":{\"k\":\"v\",\"q\":[null]}";

static void t_every_value_type_is_handed_on_with_its_value_and_text(ctest_t *test) {
    CHECK(test, handed_on_equals_sent(test, every_type, ""));
    CHECK(test, handed_on_bytes_are(test, every_type,
                                    "{\"s\":\"text\",\"i\":-12,\"z\":-0,\"f\":1.50,\"e\":1E+2,\"g\":-12.5e-3,"
                                    "\"big\":18446744073709551616123,\"t\":true,\"u\":false,\"n\":null,"
                                    "\"a\":[1,\"x\",false,[],{}],\"o\":{\"k\":\"v\",\"q\":[null]}}"));
}

static void t_every_escape_is_handed_on_as_the_same_decoded_bytes(ctest_t *test) {
    static const char escapes[] = "\"e\":\"\\\"\\\\\\/\\b\\f\\n\\r\\t\\u0041\\u00e9\\ud83d\\ude00\\u0000\\u001f\"";
    static const char decoded[] = "\"\\/\b\f\n\r\tA\xc3\xa9\xf0\x9f\x98\x80";
    core_str_t text = {NULL, 0};
    wrapkit_scratch *used = routed_call(test, call_with(escapes, ""));
    CHECK(test, core_arena_init(&parse_arena, parse_memory, sizeof parse_memory));
    CHECK(test, json_get_str(json_obj_get(parsed(core_buf_str(&used->args)), core_str_from_cstr("e")), &text));
    CHECK_EQ_U64(test, text.len, sizeof decoded - 1u + 2u);
    CHECK_EQ_MEM(test, text.ptr, sizeof decoded - 1u, decoded, sizeof decoded - 1u);
    CHECK(test, text.ptr[sizeof decoded - 1u] == '\0' && text.ptr[sizeof decoded] == '\x1f');
    CHECK(test, handed_on_equals_sent(test, escapes, ""));
    CHECK(test, core_str_eq(core_buf_str(&used->args),
                            core_str_from_cstr("{\"e\":\"\\\"\\\\/\\u0008\\u000c\\u000a\\u000d\\u0009A\xc3\xa9\xf0\x9f\x98\x80"
                                               "\\u0000\\u001f\"}")));
}

static void t_non_ascii_keys_and_text_are_handed_on_verbatim(ctest_t *test) {
    static const char members[] = "\"\xe5\x90\x8d\xe5\x89\x8d\":\"\xd0\x90\xd0\xbd\xd0\xb0 \xc3\xa9\",\"k\\u00e9y\":1";
    CHECK(test, handed_on_equals_sent(test, members, ""));
    CHECK(test, handed_on_bytes_are(test, members,
                                    "{\"\xe5\x90\x8d\xe5\x89\x8d\":\"\xd0\x90\xd0\xbd\xd0\xb0 \xc3\xa9\",\"k\xc3\xa9y\":1}"));
}

static void t_member_order_is_kept_and_only_the_top_level_action_is_removed(ctest_t *test) {
    CHECK(test, handed_on_equals_sent(test, "\"z\":1,\"a\":{\"action\":\"inner\"}", "\"m\":2,\"b\":[{\"action\":3}]"));
    wrapkit_scratch *used = routed_call(test, call_with("\"z\":1,\"a\":{\"action\":\"inner\"}", "\"m\":2"));
    CHECK(test, core_str_eq(core_buf_str(&used->args), core_str_from_cstr("{\"z\":1,\"a\":{\"action\":\"inner\"},\"m\":2}")));
}

static void t_whitespace_between_tokens_is_not_handed_on(ctest_t *test) {
    CHECK(test, handed_on_bytes_are(test, "\"x\" :\n [ 1 ,\t2 ] , \"y\" : { }", "{\"x\":[1,2],\"y\":{}}"));
}

static const char *nested(size_t levels) {
    static char storage[BODY_BYTES];
    size_t length = 0;
    memset(storage, 0, sizeof storage);
    memcpy(storage, "\"deep\":", 7);
    length = 7;
    memset(storage + length, '[', levels);
    length += levels;
    storage[length++] = '1';
    memset(storage + length, ']', levels);
    return storage;
}

static void t_nesting_to_the_parsers_limit_is_handed_on(ctest_t *test) {
    size_t levels = DEPTH_MOST - ARGUMENTS_DEPTH;
    CHECK(test, handed_on_equals_sent(test, nested(levels), ""));
    mcp_in_t deeper = wrapkit_in(NULL, NULL, NULL, call_with(nested(levels + 1u), ""));
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&deeper), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_ANSWERED);
    CHECK_EQ_U64(test, wrapkit_two_pass().status.status, 400);
}

static void t_a_repeated_key_is_refused_before_any_tool_as_today(ctest_t *test) {
    mcp_in_t request = wrapkit_in(NULL, NULL, NULL, call_with("\"x\":1,\"x\":2", ""));
    wrapkit_section_sizes();
    CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
    CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_ANSWERED);
}

static void t_the_tool_gets_the_same_text_from_the_handed_on_bytes(ctest_t *test) {
    static const char *const members[] = {every_type, "\"\xe5\x90\x8d\":\"\\u00e9\\n\"", "\"break\":false,\"x\":[[[]]]"};
    wrapkit_section_sizes();
    for (size_t index = 0; index < sizeof members / sizeof members[0]; index++) {
        mcp_in_t request = wrapkit_in(NULL, NULL, NULL, call_with(members[index], ""));
        CHECK_EQ_U64(test, wrapkit_compare(&request), WRAPKIT_SAME);
        CHECK_EQ_U64(test, wrapkit_routed(), MCPWRAP_CALL);
    }
}

CTEST_SUITE("mcpwrap_args",
            {"every_value_type_is_handed_on_with_its_value_and_text", t_every_value_type_is_handed_on_with_its_value_and_text},
            {"every_escape_is_handed_on_as_the_same_decoded_bytes", t_every_escape_is_handed_on_as_the_same_decoded_bytes},
            {"non_ascii_keys_and_text_are_handed_on_verbatim", t_non_ascii_keys_and_text_are_handed_on_verbatim},
            {"member_order_is_kept_and_only_the_top_level_action_is_removed",
             t_member_order_is_kept_and_only_the_top_level_action_is_removed},
            {"whitespace_between_tokens_is_not_handed_on", t_whitespace_between_tokens_is_not_handed_on},
            {"nesting_to_the_parsers_limit_is_handed_on", t_nesting_to_the_parsers_limit_is_handed_on},
            {"a_repeated_key_is_refused_before_any_tool_as_today", t_a_repeated_key_is_refused_before_any_tool_as_today},
            {"the_tool_gets_the_same_text_from_the_handed_on_bytes", t_the_tool_gets_the_same_text_from_the_handed_on_bytes})
