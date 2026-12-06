#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/io/httpsx/tests/kit.h"
#include "tls_peer.h"

typedef enum framing_t { FRAMING_LENGTH = 0, FRAMING_CHUNKED, FRAMINGS } framing_t;

static const char k_host[] = TLS_PEER_HOST;
static const unsigned k_statuses[] = {429, 503};
static char g_answer[1024];

static bool ready(void)
{
    kit_reset();
    kit_dns_cstr(k_host, 1u);
    return kit_init(kit_x());
}

static void put_status(core_buf_t *out, unsigned status)
{
    core_buf_put_str(out, core_str_from_cstr("HTTP/1.1 "));
    core_buf_put_u64(out, status);
    core_buf_put_str(out, core_str_from_cstr(status == 429u ? " Too Many Requests\r\n" : " Service Unavailable\r\n"));
}

static void put_body(core_buf_t *out, framing_t framing)
{
    if (framing == FRAMING_LENGTH) {
        core_buf_put_str(out, core_str_from_cstr("Content-Length: 4\r\n\r\nwait"));
    } else {
        core_buf_put_str(out, core_str_from_cstr("Transfer-Encoding: chunked\r\n\r\n4\r\nwait\r\n0\r\n\r\n"));
    }
}

static size_t answer_with(unsigned status, framing_t framing, const char *headers)
{
    core_buf_t answer;
    if (!core_buf_init(&answer, g_answer, sizeof g_answer)) {
        return 0;
    }
    put_status(&answer, status);
    core_buf_put_str(&answer, core_str_from_cstr(headers));
    put_body(&answer, framing);
    return core_buf_overflow(&answer) ? 0u : core_buf_len(&answer);
}

static uint32_t retry_after_of(ctest_t *t, unsigned status, framing_t framing, const char *headers)
{
    httpsx_response_t response;
    httpsx_request_t request = kit_get(k_host, "/v1/items");
    size_t len;
    CHECK(t, ready());
    len = answer_with(status, framing, headers);
    CHECK(t, len > 0u);
    kit_answer(g_answer, len, KIT_END_HANG);
    memset(&response, 0xA5, sizeof response);
    CHECK_EQ_U64(t, kit_exchange(&request, 64, &response), HTTPSX_OK);
    CHECK_EQ_U64(t, response.status, status);
    CHECK_EQ_MEM(t, kit_body(), response.body_len, "wait", 4u);
    return response.retry_after_s;
}

static void check_every_answer(ctest_t *t, const char *headers, uint32_t want)
{
    for (size_t status = 0; status < sizeof k_statuses / sizeof k_statuses[0]; status++) {
        for (int framing = 0; framing < FRAMINGS; framing++) {
            CHECK_EQ_U64(t, retry_after_of(t, k_statuses[status], (framing_t) framing, headers), want);
        }
    }
}

static void t_delta_seconds_are_returned(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 120\r\n", 120);
}

static void t_absent_header_is_zero(ctest_t *t)
{
    check_every_answer(t, "Content-Type: text/plain\r\n", 0);
}

static void t_http_date_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: Wed, 21 Oct 2026 07:28:00 GMT\r\n", 0);
}

static void t_negative_number_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: -5\r\n", 0);
}

static void t_signed_number_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: +5\r\n", 0);
}

static void t_fraction_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 1.5\r\n", 0);
}

static void t_trailing_letters_are_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 12s\r\n", 0);
}

static void t_inner_space_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 1 2\r\n", 0);
}

static void t_empty_value_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After:\r\n", 0);
}

static void t_one_day_is_the_largest_value(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 86400\r\n", 86400);
}

static void t_more_than_one_day_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 86401\r\n", 0);
}

static void t_overflowing_number_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 99999999999999999999999\r\n", 0);
}

static void t_zero_is_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 0\r\n", 0);
}

static void t_leading_zeros_are_allowed(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 0030\r\n", 30);
}

static void t_surrounding_spaces_are_allowed(ctest_t *t)
{
    check_every_answer(t, "Retry-After: \t 45 \r\n", 45);
}

static void t_name_is_case_insensitive(ctest_t *t)
{
    check_every_answer(t, "RETRY-after: 7\r\n", 7);
}

static void t_two_headers_are_zero(ctest_t *t)
{
    check_every_answer(t, "Retry-After: 7\r\nRetry-After: 7\r\n", 0);
}

static void t_a_trailer_is_not_the_header(ctest_t *t)
{
    httpsx_response_t response;
    httpsx_request_t request = kit_get(k_host, "/v1/items");
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 429 Too Many Requests\r\nTransfer-Encoding: chunked\r\n\r\n"
                    "4\r\nwait\r\n0\r\nRetry-After: 9\r\n\r\n",
                    KIT_END_HANG);
    CHECK_EQ_U64(t, kit_exchange(&request, 64, &response), HTTPSX_OK);
    CHECK_EQ_U64(t, response.status, 429);
    CHECK_EQ_U64(t, response.retry_after_s, 0);
}

static void t_a_failed_exchange_reports_zero(ctest_t *t)
{
    httpsx_response_t response;
    httpsx_request_t request = kit_get(k_host, "/v1/items");
    CHECK(t, ready());
    kit_answer_cstr("HTTP/1.1 429 Too Many Requests\r\nRetry-After: 9\r\nContent-Length: 400\r\n\r\nwait",
                    KIT_END_HANG);
    memset(&response, 0xA5, sizeof response);
    CHECK_EQ_U64(t, kit_exchange(&request, 64, &response), HTTPSX_E_TOO_LARGE);
    CHECK_EQ_U64(t, response.retry_after_s, 0);
    CHECK_EQ_U64(t, response.status, 0);
}

static void t_the_next_exchange_starts_from_zero(ctest_t *t)
{
    httpsx_response_t response;
    httpsx_request_t request = kit_get(k_host, "/v1/items");
    CHECK_EQ_U64(t, retry_after_of(t, 503, FRAMING_LENGTH, "Retry-After: 60\r\n"), 60);
    kit_answer_cstr("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok", KIT_END_HANG);
    CHECK_EQ_U64(t, kit_exchange(&request, 64, &response), HTTPSX_OK);
    CHECK_EQ_U64(t, response.status, 200);
    CHECK_EQ_U64(t, response.retry_after_s, 0);
}

CTEST_SUITE("httpsx_retry_after",
    {"delta_seconds_are_returned", t_delta_seconds_are_returned},
    {"absent_header_is_zero", t_absent_header_is_zero},
    {"http_date_is_zero", t_http_date_is_zero},
    {"negative_number_is_zero", t_negative_number_is_zero},
    {"signed_number_is_zero", t_signed_number_is_zero},
    {"fraction_is_zero", t_fraction_is_zero},
    {"trailing_letters_are_zero", t_trailing_letters_are_zero},
    {"inner_space_is_zero", t_inner_space_is_zero},
    {"empty_value_is_zero", t_empty_value_is_zero},
    {"one_day_is_the_largest_value", t_one_day_is_the_largest_value},
    {"more_than_one_day_is_zero", t_more_than_one_day_is_zero},
    {"overflowing_number_is_zero", t_overflowing_number_is_zero},
    {"zero_is_zero", t_zero_is_zero},
    {"leading_zeros_are_allowed", t_leading_zeros_are_allowed},
    {"surrounding_spaces_are_allowed", t_surrounding_spaces_are_allowed},
    {"name_is_case_insensitive", t_name_is_case_insensitive},
    {"two_headers_are_zero", t_two_headers_are_zero},
    {"a_trailer_is_not_the_header", t_a_trailer_is_not_the_header},
    {"a_failed_exchange_reports_zero", t_a_failed_exchange_reports_zero},
    {"the_next_exchange_starts_from_zero", t_the_next_exchange_starts_from_zero})
