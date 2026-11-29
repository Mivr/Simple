#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"

core_str_t fx_s(const char *c);
const mcp_server_t *fx_server(void);
void fx_caps(size_t arena, size_t text, size_t body);
bool fx_post(const mcp_server_t *srv, const char *version, const char *method, const char *name, const char *body);
uint16_t fx_status(void);
bool fx_has_body(void);
size_t fx_body_len(void);
size_t fx_arena_used(void);
core_str_t fx_body(void);
const json_value_t *fx_root(void);
bool fx_i64_is(const json_value_t *root, const char *path, int64_t want);
json_type_t fx_type(const json_value_t *root, const char *path);
size_t fx_len(const json_value_t *root, const char *path);
bool fx_is_result(const json_value_t *root);
bool fx_is_error(const json_value_t *root, int64_t code);

static const char k_list[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}";
static const char k_bad[] = "{\"jsonrpc\":";

static void expect_refused_with_empty_body(ctest_t *t, size_t body_cap, const char *request) {
    fx_caps(SIZE_MAX, SIZE_MAX, body_cap);
    CHECK(t, !fx_post(fx_server(), "2025-11-25", NULL, NULL, request));
    CHECK_EQ_I64(t, fx_status(), 500);
    CHECK(t, !fx_has_body());
    CHECK_EQ_U64(t, fx_body_len(), 0);
    CHECK_EQ_U64(t, fx_arena_used(), 0);
}

static void t_body_too_small_returns_false_with_an_empty_body_and_500(ctest_t *t) {
    expect_refused_with_empty_body(t, 64, k_list);
    expect_refused_with_empty_body(t, 300, k_list);
}

static void t_body_too_small_even_for_an_error_returns_false(ctest_t *t) {
    expect_refused_with_empty_body(t, 8, k_bad);
    expect_refused_with_empty_body(t, 0, k_bad);
    expect_refused_with_empty_body(t, 1, k_list);
}

static void t_body_one_byte_larger_than_the_response_is_enough(ctest_t *t) {
    static char full[8192];
    size_t n;
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, k_list));
    n = fx_body().len;
    CHECK(t, n > 0 && n < sizeof full);
    memcpy(full, fx_body().ptr, n < sizeof full ? n : 0);
    fx_caps(SIZE_MAX, SIZE_MAX, n + 1);
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 200);
    CHECK_EQ_MEM(t, fx_body().ptr, fx_body().len, full, n);
    expect_refused_with_empty_body(t, n, k_list);
}

static void t_arena_too_small_for_the_request_is_an_internal_error(ctest_t *t) {
    const json_value_t *root;
    fx_caps(64, SIZE_MAX, SIZE_MAX);
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 500);
    CHECK(t, fx_has_body());
    root = fx_root();
    CHECK(t, fx_is_error(root, -32603));
    CHECK_EQ_I64(t, fx_type(root, "id"), JSON_NULL);
    fx_caps(0, SIZE_MAX, SIZE_MAX);
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, k_list));
    CHECK_EQ_I64(t, fx_status(), 500);
    CHECK(t, fx_is_error(fx_root(), -32603));
}

static void check_answer_at_arena_cap(ctest_t *t, size_t cap, bool *saw_schema_exhaustion, bool *saw_success) {
    const json_value_t *root;
    fx_caps(cap, SIZE_MAX, SIZE_MAX);
    CHECK(t, fx_post(fx_server(), "2025-11-25", NULL, NULL, k_list));
    root = fx_root();
    CHECK(t, fx_has_body() && root != NULL);
    CHECK(t, fx_status() == 200 || fx_status() == 500);
    if (fx_status() == 500) {
        CHECK(t, fx_is_error(root, -32603));
        *saw_schema_exhaustion = *saw_schema_exhaustion || fx_i64_is(root, "id", 2);
    } else {
        CHECK(t, fx_is_result(root));
        CHECK_EQ_U64(t, fx_len(root, "result>tools"), 5);
        *saw_success = true;
    }
    CHECK_EQ_U64(t, fx_arena_used(), 0);
}

static void t_every_arena_size_answers_a_complete_response(ctest_t *t) {
    bool saw_schema_exhaustion = false;
    bool saw_success = false;
    for (size_t cap = 0; cap <= 8192; cap += 16) {
        check_answer_at_arena_cap(t, cap, &saw_schema_exhaustion, &saw_success);
    }
    CHECK(t, saw_schema_exhaustion);
    CHECK(t, saw_success);
}

static _Alignas(64) unsigned char g_mem[4096];
static char g_text_mem[256];
static char g_body_mem[8192];
static core_arena_t g_arena;
static core_buf_t g_text;
static core_buf_t g_body;
static mcp_out_t g_out;
static mcp_in_t g_in;

static bool fresh(ctest_t *t) {
    g_in.protocol_version = fx_s("2025-11-25");
    g_in.method = (core_str_t){NULL, 0};
    g_in.name = (core_str_t){NULL, 0};
    g_in.body = fx_s(k_list);
    g_out.status = 0;
    g_out.has_body = true;
    CHECK(t, core_arena_init(&g_arena, g_mem, sizeof g_mem));
    CHECK(t, core_buf_init(&g_text, g_text_mem, sizeof g_text_mem));
    CHECK(t, core_buf_init(&g_body, g_body_mem, sizeof g_body_mem));
    return true;
}

static void expect_invalid(ctest_t *t, bool handled) {
    CHECK(t, !handled);
    CHECK_EQ_I64(t, g_out.status, 500);
    CHECK(t, !g_out.has_body);
    CHECK_EQ_U64(t, core_buf_len(&g_body), 0);
    CHECK_EQ_U64(t, core_arena_used(&g_arena), 0);
}

static void t_null_arguments_return_false(ctest_t *t) {
    const mcp_server_t *srv = fx_server();
    CHECK(t, fresh(t));
    expect_invalid(t, mcp_handle(NULL, &g_in, &g_arena, &g_text, &g_body, &g_out));
    expect_invalid(t, mcp_handle(srv, NULL, &g_arena, &g_text, &g_body, &g_out));
    expect_invalid(t, mcp_handle(srv, &g_in, NULL, &g_text, &g_body, &g_out));
    expect_invalid(t, mcp_handle(srv, &g_in, &g_arena, NULL, &g_body, &g_out));
    expect_invalid(t, mcp_handle(srv, &g_in, &g_arena, &g_text, NULL, &g_out));
    expect_invalid(t, mcp_handle(srv, &g_in, &g_arena, &g_body, &g_body, &g_out));
    CHECK(t, !mcp_handle(srv, &g_in, &g_arena, &g_text, &g_body, NULL));
    CHECK_EQ_U64(t, core_buf_len(&g_body), 0);
}

static void t_buffers_that_are_not_fresh_are_invalid(ctest_t *t) {
    const mcp_server_t *srv = fx_server();
    CHECK(t, fresh(t));
    core_buf_put_str(&g_body, fx_s("stale"));
    expect_invalid(t, mcp_handle(srv, &g_in, &g_arena, &g_text, &g_body, &g_out));
    CHECK(t, fresh(t));
    core_buf_put_str(&g_text, fx_s("stale"));
    expect_invalid(t, mcp_handle(srv, &g_in, &g_arena, &g_text, &g_body, &g_out));
    CHECK(t, fresh(t));
    core_buf_put(&g_text, NULL, 1);
    expect_invalid(t, mcp_handle(srv, &g_in, &g_arena, &g_text, &g_body, &g_out));
}

static void t_slices_with_a_null_pointer_and_a_length_are_invalid(ctest_t *t) {
    static mcp_tool_t tool;
    static mcp_toolset_t set;
    static mcp_server_t srv;
    CHECK(t, fresh(t));
    g_in.body = (core_str_t){NULL, 3};
    expect_invalid(t, mcp_handle(fx_server(), &g_in, &g_arena, &g_text, &g_body, &g_out));
    CHECK(t, fresh(t));
    g_in.name = (core_str_t){NULL, 1};
    expect_invalid(t, mcp_handle(fx_server(), &g_in, &g_arena, &g_text, &g_body, &g_out));
    srv = *fx_server();
    tool = srv.toolsets[0].tools[0];
    tool.input_schema = (core_str_t){NULL, 2};
    set = (mcp_toolset_t){&tool, 1, srv.toolsets[0].ctx};
    srv.toolsets = &set;
    srv.n_toolsets = 1;
    CHECK(t, fresh(t));
    expect_invalid(t, mcp_handle(&srv, &g_in, &g_arena, &g_text, &g_body, &g_out));
    set.tools = NULL;
    expect_invalid(t, mcp_handle(&srv, &g_in, &g_arena, &g_text, &g_body, &g_out));
}

static void t_arena_is_rewound_to_its_mark_after_the_call(ctest_t *t) {
    void *held;
    size_t before;
    CHECK(t, fresh(t));
    held = core_arena_alloc(&g_arena, 100, 8);
    CHECK(t, held != NULL);
    before = core_arena_used(&g_arena);
    CHECK(t, mcp_handle(fx_server(), &g_in, &g_arena, &g_text, &g_body, &g_out));
    CHECK_EQ_I64(t, g_out.status, 200);
    CHECK(t, g_out.has_body);
    CHECK_EQ_U64(t, core_arena_used(&g_arena), before);
    CHECK(t, core_str_find(core_buf_str(&g_body), fx_s("\"readOnlyHint\":true")) != SIZE_MAX);
}

CTEST_SUITE("mcp_limits",
            {"body_too_small_returns_false_with_an_empty_body_and_500",
             t_body_too_small_returns_false_with_an_empty_body_and_500},
            {"body_too_small_even_for_an_error_returns_false", t_body_too_small_even_for_an_error_returns_false},
            {"body_one_byte_larger_than_the_response_is_enough", t_body_one_byte_larger_than_the_response_is_enough},
            {"arena_too_small_for_the_request_is_an_internal_error",
             t_arena_too_small_for_the_request_is_an_internal_error},
            {"every_arena_size_answers_a_complete_response", t_every_arena_size_answers_a_complete_response},
            {"null_arguments_return_false", t_null_arguments_return_false},
            {"buffers_that_are_not_fresh_are_invalid", t_buffers_that_are_not_fresh_are_invalid},
            {"slices_with_a_null_pointer_and_a_length_are_invalid",
             t_slices_with_a_null_pointer_and_a_length_are_invalid},
            {"arena_is_rewound_to_its_mark_after_the_call", t_arena_is_rewound_to_its_mark_after_the_call})
