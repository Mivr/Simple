#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/outside/parity_outside.h"

static parity_outside_route route;

static parity_outside_request request_of(const char *host, const char *path, const char *body) {
    return (parity_outside_request){core_str_from_cstr("POST"), core_str_from_cstr(host), core_str_from_cstr(path),
                                    core_str_from_cstr(body)};
}

static bool routed(const char *host, const char *path, const char *body, uint32_t services) {
    parity_outside_request request = request_of(host, path, body);
    return parity_outside_route_of(&request, services, &route);
}

static bool operation_is(const char *expected) {
    return core_str_eq(parity_outside_operation(&route), core_str_from_cstr(expected));
}

static void t_an_icash_request_is_named_by_its_method(ctest_t *test) {
    CHECK(test, routed("v5.icash.bg", "/clientapi/v1/login", "api_key=k&nonce=1", PARITY_OUTSIDE_ICASH));
    CHECK_EQ_STR(test, route.service, "icash");
    CHECK(test, operation_is("login"));
    CHECK(test, routed("v5.icash.bg", "/clientapi/v1/operations-list", "a=1&OperationStatus=POS_OPEN&b=2",
                       PARITY_OUTSIDE_ALL));
    CHECK(test, operation_is("operations-list.pos_open"));
    CHECK(test, routed("v5.icash.bg", "/clientapi/v1/add-sale-item-group", "EditSaleItemGroupID=4&x=1",
                       PARITY_OUTSIDE_ICASH));
    CHECK(test, operation_is("add-sale-item-group.update"));
    CHECK(test, routed("v5.icash.bg", "/clientapi/v1/add-sale-item-group", "XEditSaleItemGroupID=4",
                       PARITY_OUTSIDE_ICASH));
    CHECK(test, operation_is("add-sale-item-group"));
}

static void t_a_service_not_asked_for_is_not_routed(ctest_t *test) {
    CHECK(test, !routed("v5.icash.bg", "/clientapi/v1/login", "", PARITY_OUTSIDE_D1 | PARITY_OUTSIDE_VIVA));
    CHECK(test, !routed("api.cloudflare.com", "/client/v4/x", "", PARITY_OUTSIDE_ICASH));
    CHECK(test, !routed("www.vivapayments.com", "/api/wallets", "", PARITY_OUTSIDE_D1));
    CHECK(test, !routed("sign-in.example.com", "/cdn-cgi/access/certs", "", PARITY_OUTSIDE_ALL));
    CHECK(test, !routed("v5.icash.bg", "/clientapi/v1/", "", PARITY_OUTSIDE_ICASH));
    CHECK(test, !routed("v5.icash.bg", "/other/login", "", PARITY_OUTSIDE_ICASH));
}

static void t_a_viva_request_is_named_by_its_path(ctest_t *test) {
    CHECK(test, routed("www.vivapayments.com", "/api/wallets?x=1", "", PARITY_OUTSIDE_VIVA));
    CHECK_EQ_STR(test, route.service, "viva");
    CHECK(test, operation_is("api.wallets"));
    CHECK(test, routed("accounts.vivapayments.com", "/Connect/token", "", PARITY_OUTSIDE_VIVA));
    CHECK(test, operation_is("connect.token"));
    CHECK(test, routed("api.vivapayments.com", "//checkout/v2/orders", "", PARITY_OUTSIDE_VIVA));
    CHECK(test, operation_is("checkout.v2.orders"));
    CHECK(test, !routed("api.vivapayments.com", "?x", "", PARITY_OUTSIDE_VIVA));
    CHECK(test, !routed("api.vivapayments.com", "/", "", PARITY_OUTSIDE_VIVA));
}

static bool d1_named(const char *body, const char *expected) {
    return routed("api.cloudflare.com", "/client/v4/accounts/a/d1/database/b/query", body, PARITY_OUTSIDE_D1) && operation_is(expected);
}

static void t_a_d1_request_is_routed_to_d1(ctest_t *test) {
    CHECK(test, d1_named("{}", "query"));
    CHECK_EQ_STR(test, route.service, "d1");
    CHECK(test, !routed("api.cloudflare.com", "/client/v4/accounts/a/d1/database/b/raw", "{}", PARITY_OUTSIDE_D1));
}

static void t_a_d1_read_is_named_by_its_stream(ctest_t *test) {
    CHECK(test, d1_named("{\"sql\":\"SELECT * FROM (SELECT strftime(x) AS k, id FROM reservations) WHERE k > ?\"}", "query.select.changed"));
    CHECK(test, d1_named("{\"sql\":\"WITH p AS (SELECT id FROM event) SELECT p.id FROM p LEFT JOIN event_series\"}", "query.select.events"));
    CHECK(test, d1_named("{\"sql\":\"SELECT * FROM (SELECT id FROM event_series) WHERE id > ?\"}", "query.select.series"));
    CHECK(test, d1_named("{\"sql\":\"SELECT value FROM json_each(?) WHERE 1\"}", "query.select.missing"));
    CHECK(test, d1_named("{\"sql\":\"select * FROM (SELECT id FROM reservations) WHERE id = ?\"}", "query.select.check"));
    CHECK(test, d1_named("{\"sql\":\"SELECT * FROM (SELECT id FROM reservations) WHERE id > ? ORDER BY id\"}", "query.select.all"));
    CHECK(test, d1_named("{\"sql\":\"UPDATE reservations SET a = 1 WHERE id = ?\"}", "query.update"));
    CHECK(test, d1_named("{\"sql\":\"WITHOUT AS k,\"}", "query.without"));
}

static void t_a_d1_query_is_named_by_its_sql_verb(ctest_t *test) {
    CHECK(test, d1_named("{\"sql\":\"SELECT * FROM (SELECT 1)\",\"params\":[]}", "query.select"));
    CHECK(test, d1_named("{\"sql\":\"INSERT INTO reservations VALUES (?)\"}", "query.insert"));
    CHECK(test, d1_named("{\"sql\" : \" update reservations SET x = ?\"}", "query.update"));
    CHECK(test, d1_named("{\"params\":[],\"sql\":\"DELETE FROM t\"}", "query.delete"));
    CHECK(test, d1_named("{\"sql\":\"\"}", "query"));
    CHECK(test, d1_named("{\"sql\":12}", "query"));
    CHECK(test, d1_named("{\"sql\"", "query"));
    CHECK(test, d1_named("{\"sql\":\"", "query"));
}

static bool routed_cut(const char *body, size_t cut) {
    parity_outside_request request = request_of("v5.icash.bg", "/clientapi/v1/operations-list", body);
    request.body.len -= cut;
    return parity_outside_route_of(&request, PARITY_OUTSIDE_ICASH, &route);
}

static bool list_named(const char *body, const char *expected) {
    return routed("v5.icash.bg", "/clientapi/v1/operations-list", body, PARITY_OUTSIDE_ICASH) && operation_is(expected);
}

static void t_a_form_field_is_matched_by_its_whole_name(ctest_t *test) {
    CHECK(test, list_named("OperationStatusX=NORMAL", "operations-list"));
    CHECK(test, list_named("a=1&OperationStatus", "operations-list"));
    CHECK(test, routed_cut("a=1&OperationStatus=N", 2u) && operation_is("operations-list"));
    CHECK(test, list_named("a=1&OperationStatus=", "operations-list."));
    CHECK(test, list_named("OperationStatus=Deleted&a=1", "operations-list.deleted"));
}

static void t_a_status_too_long_for_the_operation_is_refused(ctest_t *test) {
    char body[120];
    memset(body, 'x', sizeof body);
    memcpy(body, "OperationStatus=", 16);
    body[16u + PARITY_OUTSIDE_OPERATION_BYTES - 15u] = '\0';
    CHECK(test, !routed("v5.icash.bg", "/clientapi/v1/operations-list", body, PARITY_OUTSIDE_ICASH));
    body[16u + PARITY_OUTSIDE_OPERATION_BYTES - 16u] = '\0';
    CHECK(test, routed("v5.icash.bg", "/clientapi/v1/operations-list", body, PARITY_OUTSIDE_ICASH));
    CHECK_EQ_U64(test, parity_outside_operation(&route).len, PARITY_OUTSIDE_OPERATION_BYTES);
}

static void t_an_operation_too_long_is_refused(ctest_t *test) {
    char path[160];
    memset(path, 'a', sizeof path);
    memcpy(path, "/clientapi/v1/", 14);
    path[sizeof path - 1u] = '\0';
    CHECK(test, !routed("v5.icash.bg", path, "", PARITY_OUTSIDE_ICASH));
    path[14u + PARITY_OUTSIDE_OPERATION_BYTES] = '\0';
    CHECK(test, routed("v5.icash.bg", path, "", PARITY_OUTSIDE_ICASH));
    CHECK_EQ_U64(test, parity_outside_operation(&route).len, PARITY_OUTSIDE_OPERATION_BYTES);
    CHECK(test, !parity_outside_route_of(NULL, PARITY_OUTSIDE_ALL, &route));
    CHECK_EQ_U64(test, parity_outside_operation(NULL).len, 0);
    route.length = PARITY_OUTSIDE_OPERATION_BYTES + 1u;
    CHECK_EQ_U64(test, parity_outside_operation(&route).len, 0);
}

CTEST_SUITE("outside_route", {"an_icash_request_is_named_by_its_method", t_an_icash_request_is_named_by_its_method},
            {"a_service_not_asked_for_is_not_routed", t_a_service_not_asked_for_is_not_routed},
            {"a_viva_request_is_named_by_its_path", t_a_viva_request_is_named_by_its_path},
            {"a_d1_request_is_routed_to_d1", t_a_d1_request_is_routed_to_d1},
            {"a_d1_query_is_named_by_its_sql_verb", t_a_d1_query_is_named_by_its_sql_verb},
            {"a_d1_read_is_named_by_its_stream", t_a_d1_read_is_named_by_its_stream},
            {"a_form_field_is_matched_by_its_whole_name", t_a_form_field_is_matched_by_its_whole_name},
            {"a_status_too_long_for_the_operation_is_refused", t_a_status_too_long_for_the_operation_is_refused},
            {"an_operation_too_long_is_refused", t_an_operation_too_long_is_refused})
