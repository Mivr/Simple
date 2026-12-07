#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

enum { CASES = 2048, ANSWERS = 11, TOKEN_FORMS = 4, STATUS_LINE_BYTES = 12 };

typedef struct pinned_answer {
    uint16_t status;
    const char *bytes;
} pinned_answer;

static const pinned_answer answers[ANSWERS] = {
    {400, "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {403, "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {404, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {405, "HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {411, "HTTP/1.1 411 Length Required\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {413, "HTTP/1.1 413 Content Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {431, "HTTP/1.1 431 Request Header Fields Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {500, "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {501, "HTTP/1.1 501 Not Implemented\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {503, "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
    {505, "HTTP/1.1 505 HTTP Version Not Supported\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"},
};

static edgekit_case g_cases[CASES];
static edgekit_outcome g_outcome;

static bool answer_pinned(const edgekit_outcome *outcome) {
    if (outcome->returned != EDGE_REFUSED) {
        return outcome->answer_bytes == 0;
    }
    for (int index = 0; index < ANSWERS; index++) {
        if (strncmp(outcome->answer, answers[index].bytes, STATUS_LINE_BYTES) == 0) {
            return strlen(answers[index].bytes) == outcome->answer_bytes &&
                   memcmp(outcome->answer, answers[index].bytes, outcome->answer_bytes) == 0;
        }
    }
    return false;
}

static bool wiped(const edgekit_outcome *outcome) {
    const edge_frame *frame = edgekit_frame();
    const unsigned char *event = edgekit_event();
    bool rest = edgekit_zero(event + outcome->len, EDGEKIT_EVENT_BYTES - outcome->len);
    if (outcome->returned == EDGE_NEED_MORE) {
        return rest && !edgekit_zero(frame->bytes, frame->len);
    }
    return rest && edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES);
}

static void check_case(ctest_t *test, const edgekit_case *item, uint64_t pinned) {
    core_str_t token = edgekit_token_text((edgekit_token)item->token);
    CHECK(test, edgekit_run_case(item, &g_outcome));
    CHECK_EQ_U64(test, edgekit_pack(&g_outcome), pinned);
    CHECK(test, edgekit_parts_true(item, &g_outcome));
    CHECK(test, edgekit_valid(&g_outcome));
    CHECK(test, answer_pinned(&g_outcome));
    CHECK(test, wiped(&g_outcome));
    CHECK(test, edgekit_secret_absent(token, edgekit_event(), g_outcome.len));
}

static void check_token_form(ctest_t *test, uint8_t form) {
    size_t count = edgekit_token_cases(g_cases, CASES);
    CHECK_EQ_U64(test, count, edgekit_token_table_count);
    for (size_t index = 0; index < count && index < edgekit_token_table_count; index++) {
        if (g_cases[index].form == form) {
            check_case(test, &g_cases[index], edgekit_token_table[index]);
        }
    }
}

static void t_tokens_on_a_served_post(ctest_t *test) {
    check_token_form(test, EDGEKIT_FORM_POST);
}

static void t_tokens_on_a_method_the_row_refuses(ctest_t *test) {
    check_token_form(test, EDGEKIT_FORM_GET);
}

static void t_tokens_on_an_unknown_path(ctest_t *test) {
    check_token_form(test, EDGEKIT_FORM_OTHER_PATH);
}

static void t_tokens_from_an_origin_not_allowed(ctest_t *test) {
    check_token_form(test, EDGEKIT_FORM_BAD_ORIGIN);
}

static void t_every_request_form_in_both_modes_and_clock_states(ctest_t *test) {
    size_t count = edgekit_request_cases(g_cases, CASES);
    CHECK_EQ_U64(test, count, edgekit_request_table_count);
    for (size_t index = 0; index < count && index < edgekit_request_table_count; index++) {
        check_case(test, &g_cases[index], edgekit_request_table[index]);
    }
}

static void t_every_refusal_status_has_todays_bytes(ctest_t *test) {
    size_t count = edgekit_request_cases(g_cases, CASES);
    bool seen[ANSWERS] = {false};
    for (size_t index = 0; index < count; index++) {
        CHECK(test, edgekit_run_case(&g_cases[index], &g_outcome));
        for (int answer = 0; answer < ANSWERS && g_outcome.returned == EDGE_REFUSED; answer++) {
            seen[answer] = seen[answer] || (g_outcome.answer_bytes == strlen(answers[answer].bytes) &&
                                            memcmp(g_outcome.answer, answers[answer].bytes, g_outcome.answer_bytes) == 0);
        }
    }
    for (int answer = 0; answer < ANSWERS; answer++) {
        CHECK(test, seen[answer] || answers[answer].status == 500);
    }
}

CTEST_SUITE("access_table", {"tokens_on_a_served_post", t_tokens_on_a_served_post},
            {"tokens_on_a_method_the_row_refuses", t_tokens_on_a_method_the_row_refuses},
            {"tokens_on_an_unknown_path", t_tokens_on_an_unknown_path},
            {"tokens_from_an_origin_not_allowed", t_tokens_from_an_origin_not_allowed},
            {"every_request_form_in_both_modes_and_clock_states", t_every_request_form_in_both_modes_and_clock_states},
            {"every_refusal_status_has_todays_bytes", t_every_refusal_status_has_todays_bytes})
