/* Tests for httpreq.h: http_request_write_req (exact bytes, methods, ports, order, POST/PUT heads). Public header only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpreq/httpreq.h"
#include "lib/fmt/url/url.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})
#define TAIL "Accept: */*\r\nConnection: close\r\n\r\n"

static char g_store[4096];
static core_buf_t g_b;
static const http_url_t g_url = {{"h", 1}, 443, {"/", 1}};

static void fresh(void) { (void)core_buf_init(&g_b, g_store, sizeof g_store); }

static http_field_t fld(const char *n, const char *v) {
    http_field_t f;
    f.name = core_str_from_cstr(n);
    f.value = core_str_from_cstr(v);
    return f;
}

static http_req_t mk(http_method_t m, const char *ct, const char *body) {
    http_req_t r;
    memset(&r, 0, sizeof r);
    r.method = m;
    r.product = LIT("p");
    r.version = LIT("v");
    r.content_type = core_str_from_cstr(ct);
    r.body = core_str_from_cstr(body);
    return r;
}

static void expect_ok(ctest_t *t, const http_url_t *u, const http_req_t *r, const char *want) {
    fresh();
    CHECK_EQ_I64(t, http_request_write_req(&g_b, u, r), HTTP_OK);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), want);
    CHECK_EQ_U64(t, core_buf_len(&g_b), strlen(want));
    CHECK(t, !core_buf_overflow(&g_b));
}

static void expect_err(ctest_t *t, const http_url_t *u, const http_req_t *r, http_status_t code) {
    fresh();
    core_buf_put(&g_b, "pre", 3);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, u, r), code);
    CHECK_EQ_STR(t, core_buf_cstr(&g_b), "pre");
    CHECK_EQ_U64(t, core_buf_len(&g_b), 3);
    CHECK(t, !core_buf_overflow(&g_b));
}

static void t_get_bytes(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_GET, "", "");
    expect_ok(t, &g_url, &r, "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\n" TAIL);
    r.content_type = (core_str_t){NULL, 0};
    r.body = (core_str_t){NULL, 0};
    expect_ok(t, &g_url, &r, "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\n" TAIL);
}

static void t_post_put_bytes(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_POST, "text/plain", "hello");
    expect_ok(t, &g_url, &r,
              "POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: text/plain\r\nContent-Length: 5\r\n" TAIL
              "hello");
    r.method = HTTP_METHOD_PUT;
    expect_ok(t, &g_url, &r,
              "PUT / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: text/plain\r\nContent-Length: 5\r\n" TAIL
              "hello");
}

static void t_empty_body_bytes(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_POST, "a/b", "");
    expect_ok(t, &g_url, &r, "POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 0\r\n" TAIL);
    r.method = HTTP_METHOD_PUT;
    r.body = (core_str_t){NULL, 0};
    expect_ok(t, &g_url, &r, "PUT / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 0\r\n" TAIL);
}

/* A POST of a JSON event batch, fake token. */
static void t_post_events(ctest_t *t) {
    static const char body[] = "{\"agent_id\":\"agent-1\",\"events\":[{\"seq\":1}]}";
    http_url_t u = {{"sync.example.test", 17}, 443, {"/demo/v1/events", 15}};
    http_field_t f = fld("Authorization", "Bearer fake-token-0123456789");
    http_req_t r = mk(HTTP_METHOD_POST, "application/json", body);
    r.product = LIT("simple-test");
    r.version = LIT("1");
    r.extra = &f;
    r.n_extra = 1;
    expect_ok(t, &u, &r,
              "POST /demo/v1/events HTTP/1.1\r\nHost: sync.example.test\r\n"
              "User-Agent: simple-test/1\r\n"
              "Authorization: Bearer fake-token-0123456789\r\n"
              "Content-Type: application/json\r\nContent-Length: 43\r\n"
              "Accept: */*\r\nConnection: close\r\n\r\n"
              "{\"agent_id\":\"agent-1\",\"events\":[{\"seq\":1}]}");
    CHECK_EQ_U64(t, strlen(body), 43);
}

/* A PUT of a JSON row set on a loopback port other than 443. */
static void t_put_rows(ctest_t *t) {
    static const char body[] = "{\"agent_id\":\"a\",\"rows\":[]}";
    http_url_t u = {{"localhost", 9}, 80, {"/v1/records/list", 16}};
    http_field_t f = fld("Authorization", "Bearer fake-token-0123456789");
    http_req_t r = mk(HTTP_METHOD_PUT, "application/json", body);
    r.product = LIT("simple-test");
    r.version = LIT("1");
    r.extra = &f;
    r.n_extra = 1;
    expect_ok(t, &u, &r,
              "PUT /v1/records/list HTTP/1.1\r\nHost: localhost:80\r\n"
              "User-Agent: simple-test/1\r\n"
              "Authorization: Bearer fake-token-0123456789\r\n"
              "Content-Type: application/json\r\nContent-Length: 26\r\n"
              "Accept: */*\r\nConnection: close\r\n\r\n"
              "{\"agent_id\":\"a\",\"rows\":[]}");
    CHECK_EQ_U64(t, strlen(body), 26);
}

static void t_port_and_target(ctest_t *t) {
    http_url_t u = {{"127.0.0.1", 9}, 8443, {"/a?b=c", 6}};
    http_req_t r = mk(HTTP_METHOD_POST, "x/y", "z");
    expect_ok(t, &u, &r, "POST /a?b=c HTTP/1.1\r\nHost: 127.0.0.1:8443\r\nUser-Agent: p/v\r\nContent-Type: x/y\r\nContent-Length: 1\r\n" TAIL "z");
    u.port = 1;
    expect_ok(t, &u, &r, "POST /a?b=c HTTP/1.1\r\nHost: 127.0.0.1:1\r\nUser-Agent: p/v\r\nContent-Type: x/y\r\nContent-Length: 1\r\n" TAIL "z");
    u.port = 65535;
    expect_ok(t, &u, &r, "POST /a?b=c HTTP/1.1\r\nHost: 127.0.0.1:65535\r\nUser-Agent: p/v\r\nContent-Type: x/y\r\nContent-Length: 1\r\n" TAIL "z");
    u.port = 443;
    expect_ok(t, &u, &r, "POST /a?b=c HTTP/1.1\r\nHost: 127.0.0.1\r\nUser-Agent: p/v\r\nContent-Type: x/y\r\nContent-Length: 1\r\n" TAIL "z");
}

/* Extras keep array order and sit between User-Agent and Content-Type; n_extra bounds the array. */
static void t_extras_order(ctest_t *t) {
    http_field_t f[3];
    http_req_t r = mk(HTTP_METHOD_PUT, "t/u", "b");
    f[0] = fld("X-B", "2");
    f[1] = fld("X-A", "");
    f[2] = fld("X-C", "3");
    r.extra = f;
    r.n_extra = 3;
    expect_ok(t, &g_url, &r,
              "PUT / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nX-B: 2\r\nX-A: \r\nX-C: 3\r\nContent-Type: t/u\r\nContent-Length: 1\r\n" TAIL "b");
    r.n_extra = 1;
    expect_ok(t, &g_url, &r, "PUT / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nX-B: 2\r\nContent-Type: t/u\r\nContent-Length: 1\r\n" TAIL "b");
    r.n_extra = 0;
    expect_ok(t, &g_url, &r, "PUT / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: t/u\r\nContent-Length: 1\r\n" TAIL "b");
    r.method = HTTP_METHOD_GET;
    r.content_type = (core_str_t){NULL, 0};
    r.body = (core_str_t){NULL, 0};
    r.n_extra = 2;
    expect_ok(t, &g_url, &r, "GET / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nX-B: 2\r\nX-A: \r\n" TAIL);
}

static void t_appends_after_existing(ctest_t *t) {
    const char *req = "POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 2\r\n" TAIL "xy";
    http_req_t r = mk(HTTP_METHOD_POST, "a/b", "xy");
    fresh();
    core_buf_put(&g_b, "xx", 2);
    CHECK_EQ_I64(t, http_request_write_req(&g_b, &g_url, &r), HTTP_OK);
    CHECK_EQ_U64(t, core_buf_len(&g_b), 2 + strlen(req));
    CHECK(t, memcmp(core_buf_cstr(&g_b), "xx", 2) == 0);
    CHECK(t, memcmp(core_buf_cstr(&g_b) + 2, req, strlen(req)) == 0);
}

/* GET bytes equal http_request_write_with for the same inputs. */
static void same_as_with(ctest_t *t, const http_url_t *u, const http_field_t *f, size_t n) {
    static char other[4096];
    core_buf_t o;
    http_req_t r = mk(HTTP_METHOD_GET, "", "");
    r.extra = f;
    r.n_extra = n;
    (void)core_buf_init(&o, other, sizeof other);
    CHECK_EQ_I64(t, http_request_write_with(&o, u, LIT("p"), LIT("v"), f, n), HTTP_OK);
    CHECK(t, core_buf_len(&o) > 20);
    expect_ok(t, u, &r, core_buf_cstr(&o));
}

static void t_get_equals_with(ctest_t *t) {
    http_url_t u = {{"Files.Example.net", 17}, 8080, {"/a/b.pdf?x=1", 12}};
    http_field_t f[2];
    f[0] = fld("Authorization", "Bearer fake-token-0123456789.abc_DEF~+/=");
    f[1] = fld("If-None-Match", "\"etag-7f3a\"");
    same_as_with(t, &g_url, NULL, 0);
    same_as_with(t, &u, NULL, 0);
    same_as_with(t, &u, f, 1);
    same_as_with(t, &u, f, 2);
}

/* url, product and version obey the http_request_write_with rules for every method; each refusal has the control. */
static void t_url_product_rules(ctest_t *t) {
    http_req_t r = mk(HTTP_METHOD_POST, "a/b", "x");
    const char *ok = "POST / HTTP/1.1\r\nHost: h\r\nUser-Agent: p/v\r\nContent-Type: a/b\r\nContent-Length: 1\r\n" TAIL "x";
    expect_ok(t, &g_url, &r, ok);
    expect_err(t, &(http_url_t){{"bad host!", 9}, 443, {"/", 1}}, &r, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 0, {"/", 1}}, &r, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 443, {"a", 1}}, &r, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 443, {"/a\r\n", 4}}, &r, HTTP_E_INVALID);
    expect_err(t, &(http_url_t){{"h", 1}, 443, {"", 0}}, &r, HTTP_E_INVALID);
    r.product = LIT("bad p");
    expect_err(t, &g_url, &r, HTTP_E_INVALID);
    r.product = (core_str_t){NULL, 0};
    expect_err(t, &g_url, &r, HTTP_E_INVALID);
    r.product = LIT("p");
    r.version = LIT("v\r\n");
    expect_err(t, &g_url, &r, HTTP_E_INVALID);
    r.version = (core_str_t){NULL, 0};
    expect_err(t, &g_url, &r, HTTP_E_INVALID);
    r.version = LIT("v");
    expect_ok(t, &g_url, &r, ok);
}

CTEST_SUITE("http_request_req_exact",
            { "get_bytes", t_get_bytes },
            { "post_put_bytes", t_post_put_bytes },
            { "empty_body_bytes", t_empty_body_bytes },
            { "post_events", t_post_events },
            { "put_rows", t_put_rows },
            { "port_and_target", t_port_and_target },
            { "extras_order", t_extras_order },
            { "appends_after_existing", t_appends_after_existing },
            { "get_equals_with", t_get_equals_with },
            { "url_product_rules", t_url_product_rules })
