#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/cabundle/cacert.h"
#include "lib/io/httpsx/tests/kit.h"
#include "lib/io/tls_stream/tls_stream.h"
#include "tls_peer.h"

static pnet_sys_t g_net;
static char g_ua[HTTPSX_PRODUCT_MAX + 2];

static bool init_with(const httpsx_config_t *c)
{
    httpsx_kit_reset();
    return httpsx_init(kit_x(), c);
}

static httpsx_config_t base(void)
{
    httpsx_kit_reset();
    return httpsx_kit_config();
}

static void t_the_kit_config_is_accepted(ctest_t *t)
{
    httpsx_config_t c = base();
    CHECK(t, init_with(&c));
    CHECK(t, !httpsx_init(NULL, &c));
    CHECK(t, !httpsx_init(kit_x(), NULL));
}

static void t_a_missing_net_function_is_refused(ctest_t *t)
{
    int64_t (**slots[])(void *, int) = {&g_net.so_error, &g_net.close};
    httpsx_config_t c = base();
    size_t i;
    c.net = NULL;
    CHECK(t, !init_with(&c));
    for (i = 0; i < 2u; i++) {
        g_net = *kit_net();
        *slots[i] = NULL;
        c.net = &g_net;
        CHECK(t, !init_with(&c));
    }
    g_net = *kit_net();
    g_net.now_ms = NULL;
    CHECK(t, !init_with(&c));
    g_net = *kit_net();
    g_net.resolve = NULL;
    CHECK(t, !init_with(&c));
}

static void t_missing_clocks_are_refused(ctest_t *t)
{
    static const ports_clock_ops_t no_now = {NULL};
    static const ports_wall_ops_t no_utc = {NULL};
    httpsx_config_t c = base();
    c.clock.ops = NULL;
    CHECK(t, !init_with(&c));
    c = base();
    c.clock.ops = &no_now;
    CHECK(t, !init_with(&c));
    c = base();
    c.wall.ops = NULL;
    CHECK(t, !init_with(&c));
    c = base();
    c.wall.ops = &no_utc;
    CHECK(t, !init_with(&c));
}

static void t_a_bundle_without_its_nul_is_refused(ctest_t *t)
{
    httpsx_config_t c = base();
    c.ca_pem.len -= 1u;
    CHECK(t, !init_with(&c));
    c = base();
    c.ca_pem.ptr = NULL;
    CHECK(t, !init_with(&c));
}

static void t_user_agent_must_be_a_plain_field(ctest_t *t)
{
    httpsx_config_t c = base();
    c.user_agent = core_str_from_cstr("");
    CHECK(t, !init_with(&c));
    c.user_agent = core_str_from_cstr("simple\r\nX: 1");
    CHECK(t, !init_with(&c));
    c.user_agent.ptr = NULL;
    c.user_agent.len = 3;
    CHECK(t, !init_with(&c));
    memset(g_ua, 'u', sizeof g_ua - 1u);
    c.user_agent.ptr = g_ua;
    c.user_agent.len = HTTPSX_PRODUCT_MAX + 1u;
    CHECK(t, !init_with(&c));
    c.user_agent.len = HTTPSX_PRODUCT_MAX;
    CHECK(t, init_with(&c));
}

static void t_arena_must_hold_the_bundle(ctest_t *t)
{
    httpsx_config_t c = base();
    c.heap_size = TLS_STREAM_HEAP_BYTES(c.ca_pem.len) - 1u;
    CHECK(t, !init_with(&c));
    c.heap_size += 1u;
    CHECK(t, init_with(&c));
    c.heap = NULL;
    CHECK(t, !init_with(&c));
}

static void t_arena_must_hold_the_vendored_bundle(ctest_t *t)
{
    httpsx_config_t c = base();
    c.ca_pem.ptr = NULL;
    c.ca_pem.len = 0;
    c.heap_size = TLS_STREAM_HEAP_BYTES(cabundle_cacert_len + 1u) - 1u;
    CHECK(t, !init_with(&c));
    c.heap_size = HTTPSX_HEAP_BYTES;
    CHECK(t, init_with(&c));
    CHECK(t, HTTPSX_HEAP_BYTES >= TLS_STREAM_HEAP_BYTES(cabundle_cacert_len + 1u));
}

static void t_buffers_are_required(ctest_t *t)
{
    httpsx_config_t c = base();
    c.out = NULL;
    CHECK(t, !init_with(&c));
    c = base();
    c.out_cap = 0;
    CHECK(t, !init_with(&c));
    c = base();
    c.in = NULL;
    CHECK(t, !init_with(&c));
    c = base();
    c.in_cap = HTTPSX_IN_MIN - 1u;
    CHECK(t, !init_with(&c));
    c.in_cap = HTTPSX_IN_MIN;
    CHECK(t, init_with(&c));
}

static void t_small_read_buffer_still_reads_a_long_answer(ctest_t *t)
{
    static char answer[2048];
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(TLS_PEER_HOST, "/");
    httpsx_config_t c = base();
    size_t head;
    memset(answer, 'z', sizeof answer - 1u);
    head = strlen("HTTP/1.1 200 OK\r\n\r\n");
    memcpy(answer, "HTTP/1.1 200 OK\r\n\r\n", head);
    c.in_cap = HTTPSX_IN_MIN;
    CHECK(t, init_with(&c));
    kit_dns_cstr(TLS_PEER_HOST, 1u);
    kit_answer_cstr(answer, KIT_END_CLOSE_NOTIFY);
    CHECK_EQ_U64(t, kit_exchange(&rq, sizeof answer, &rs), HTTPSX_OK);
    CHECK_EQ_U64(t, rs.body_len, sizeof answer - 1u - head);
}

static void t_a_refused_object_refuses_every_exchange(ctest_t *t)
{
    httpsx_response_t rs;
    httpsx_request_t rq = kit_get(TLS_PEER_HOST, "/");
    httpsx_config_t c = base();
    c.in = NULL;
    CHECK(t, !init_with(&c));
    CHECK_EQ_U64(t, httpsx_exchange(kit_x(), &rq, kit_now() + KIT_BUDGET, NULL, 0u, &rs), HTTPSX_E_REQUEST);
    CHECK_EQ_U64(t, kit_lookups(), 0);
}

CTEST_SUITE("httpsx_init",
    {"the_kit_config_is_accepted", t_the_kit_config_is_accepted},
    {"a_missing_net_function_is_refused", t_a_missing_net_function_is_refused},
    {"missing_clocks_are_refused", t_missing_clocks_are_refused},
    {"a_bundle_without_its_nul_is_refused", t_a_bundle_without_its_nul_is_refused},
    {"user_agent_must_be_a_plain_field", t_user_agent_must_be_a_plain_field},
    {"arena_must_hold_the_bundle", t_arena_must_hold_the_bundle},
    {"arena_must_hold_the_vendored_bundle", t_arena_must_hold_the_vendored_bundle},
    {"buffers_are_required", t_buffers_are_required},
    {"small_read_buffer_still_reads_a_long_answer", t_small_read_buffer_still_reads_a_long_answer},
    {"a_refused_object_refuses_every_exchange", t_a_refused_object_refuses_every_exchange})
