#include <string.h>

#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static httpsx_t g_x;
static unsigned char g_heap[HTTPSX_HEAP_BYTES];
static char g_out[HTTPSX_OUT_BYTES];
static char g_in[HTTPSX_IN_BYTES];
static char g_body[KIT_BODY_MAX];
static uint64_t g_deadline;

static uint64_t clock_now(void *ctx)
{
    (void) ctx;
    return kit_now();
}

static ports_wall_err_t wall_now(void *ctx, ports_wall_time_t *out)
{
    (void) ctx;
    out->sec = TLS_PEER_TIME_VALID;
    out->ms = 0;
    return PORTS_WALL_OK;
}

static const ports_clock_ops_t k_clock = {clock_now};
static const ports_wall_ops_t k_wall = {wall_now};

void httpsx_kit_reset(void)
{
    kit_net_reset();
    memset(&g_x, 0, sizeof g_x);
    memset(g_body, 0, sizeof g_body);
    g_deadline = 0;
}

void kit_dns_cstr(const char *host, uint8_t octet)
{
    kit_dns(core_str_from_cstr(host), &octet, 1u);
}

void kit_answer_cstr(const char *bytes, kit_end_t end)
{
    kit_answer(bytes, strlen(bytes), end);
}

httpsx_config_t httpsx_kit_config(void)
{
    httpsx_config_t c;
    memset(&c, 0, sizeof c);
    c.net = kit_net();
    c.clock.ops = &k_clock;
    c.wall.ops = &k_wall;
    c.ca_pem.ptr = tls_peer_ca_pem();
    c.ca_pem.len = strlen(tls_peer_ca_pem()) + 1u;
    c.user_agent = core_str_from_cstr("simple-test/0.1");
    c.heap = g_heap;
    c.heap_size = sizeof g_heap;
    c.out = g_out;
    c.out_cap = sizeof g_out;
    c.in = g_in;
    c.in_cap = sizeof g_in;
    return c;
}

bool kit_init(httpsx_t *x)
{
    httpsx_config_t c = httpsx_kit_config();
    return httpsx_init(x, &c);
}

httpsx_t *kit_x(void)
{
    return &g_x;
}

httpsx_request_t kit_get(const char *host, const char *path)
{
    httpsx_request_t rq;
    memset(&rq, 0, sizeof rq);
    rq.method = core_str_from_cstr("GET");
    rq.host = core_str_from_cstr(host);
    rq.path = core_str_from_cstr(path);
    return rq;
}

httpsx_rc_t kit_exchange(const httpsx_request_t *rq, size_t cap, httpsx_response_t *rs)
{
    g_deadline = kit_now() + KIT_BUDGET;
    return httpsx_exchange(&g_x, rq, g_deadline, g_body, cap, rs);
}

const char *kit_body(void)
{
    return g_body;
}

uint64_t kit_deadline(void)
{
    return g_deadline;
}

const unsigned char *kit_heap(void)
{
    return g_heap;
}

const char *kit_out(void)
{
    return g_out;
}

const char *kit_in(void)
{
    return g_in;
}

bool kit_all_zero(const void *p, size_t n)
{
    const unsigned char *b = p;
    size_t i;
    for (i = 0; i < n; i++) {
        if (b[i] != 0u) {
            return false;
        }
    }
    return true;
}

bool kit_holds(const void *hay, size_t n, const char *needle)
{
    core_str_t h = {hay, n};
    return core_str_find(h, core_str_from_cstr(needle)) != CORE_NPOS;
}
