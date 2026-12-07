#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

static const char CONNECT_HOST[] = TLS_PEER_HOST;
static const char CONNECT_ANSWER[] = "HTTP/1.1 204 No Content\r\n\r\n";

static bool connect_ready(uint8_t octet) {
    httpsx_kit_reset();
    kit_dns(core_str_from_cstr(CONNECT_HOST), &octet, 1u);
    kit_answer_cstr(CONNECT_ANSWER, KIT_END_HANG);
    return kit_init(kit_x());
}

static httpsx_rc_t connect_get(const char *host) {
    httpsx_response_t response;
    httpsx_request_t request = kit_get(host, "/");
    return kit_exchange(&request, 0u, &response);
}

static void t_an_answered_exchange_reports_its_connect(ctest_t *test) {
    CHECK(test, connect_ready(7u));
    CHECK_EQ_U64(test, connect_get(CONNECT_HOST), HTTPSX_OK);
    CHECK(test, httpsx_connect_began(kit_x()));
}

static void t_a_refused_connect_is_reported(ctest_t *test) {
    CHECK(test, connect_ready(8u));
    kit_addr(8u, KIT_REFUSE, KIT_ID_VALID);
    CHECK_EQ_U64(test, connect_get(CONNECT_HOST), HTTPSX_E_UNREACHABLE);
    CHECK_EQ_U64(test, kit_attempts(), 1);
    CHECK(test, httpsx_connect_began(kit_x()));
}

static void t_a_failed_lookup_reports_no_connect(ctest_t *test) {
    CHECK(test, connect_ready(9u));
    CHECK_EQ_U64(test, connect_get(CONNECT_HOST), HTTPSX_OK);
    CHECK_EQ_U64(test, connect_get("nowhere.invalid"), HTTPSX_E_UNREACHABLE);
    CHECK_EQ_U64(test, kit_attempts(), 1);
    CHECK(test, !httpsx_connect_began(kit_x()));
}

static void t_a_refused_request_clears_the_report(ctest_t *test) {
    httpsx_request_t request = kit_get(CONNECT_HOST, "/");
    CHECK(test, connect_ready(10u));
    CHECK_EQ_U64(test, connect_get(CONNECT_HOST), HTTPSX_OK);
    CHECK_EQ_U64(test, kit_exchange(&request, 0u, NULL), HTTPSX_E_REQUEST);
    CHECK(test, !httpsx_connect_began(kit_x()));
}

static void t_no_client_reports_no_connect(ctest_t *test) {
    CHECK(test, !httpsx_connect_began(NULL));
}

CTEST_SUITE("connect", {"an_answered_exchange_reports_its_connect", t_an_answered_exchange_reports_its_connect},
            {"a_refused_connect_is_reported", t_a_refused_connect_is_reported},
            {"a_failed_lookup_reports_no_connect", t_a_failed_lookup_reports_no_connect},
            {"a_refused_request_clears_the_report", t_a_refused_request_clears_the_report},
            {"no_client_reports_no_connect", t_no_client_reports_no_connect})
