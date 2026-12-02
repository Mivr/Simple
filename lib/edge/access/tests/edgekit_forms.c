#include <string.h>

#include "lib/edge/access/tests/edgekit.h"
#include "lib/fmt/claims/claims.h"

enum { POST_BODY = 40, CLAIM_ROOM = 256, REQUEST_TOKENS = 3, REQUEST_VARIANTS = 2, MODES = 2, FIRST_FORMS = 4 };

const edgekit_form edgekit_forms[] = {
    {.name = "post_mcp", .line = "POST /mcp HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "get_mcp", .line = "GET /mcp HTTP/1.1", .no_length = 1},
    {.name = "post_other", .line = "POST /other HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "post_bad_origin", .line = "POST /mcp HTTP/1.1", .headers = "Origin: https://evil.example.com\r\n", .body_bytes = POST_BODY},
    {.name = "post_query", .line = "POST /mcp?session=1 HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "post_lower_case", .line = "post /mcp HTTP/1.1", .no_length = 1},
    {.name = "put_mcp", .line = "PUT /mcp HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "delete_mcp", .line = "DELETE /mcp HTTP/1.1", .no_length = 1},
    {.name = "options_mcp", .line = "OPTIONS /mcp HTTP/1.1", .no_length = 1},
    {.name = "patch_mcp", .line = "PATCH /mcp HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "head_mcp", .line = "HEAD /mcp HTTP/1.1", .no_length = 1},
    {.name = "brew_mcp", .line = "BREW /mcp HTTP/1.1", .no_length = 1},
    {.name = "get_other", .line = "GET /other HTTP/1.1", .no_length = 1},
    {.name = "brew_other", .line = "BREW /other HTTP/1.1", .no_length = 1},
    {.name = "post_upper_path", .line = "POST /MCP HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "post_slash_path", .line = "POST /mcp/ HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "post_long_path", .path_bytes = 300, .body_bytes = POST_BODY},
    {.name = "origin_allowed", .line = "POST /mcp HTTP/1.1", .headers = "Origin: https://app.club-team.example.net\r\n", .body_bytes = POST_BODY},
    {.name = "origin_other_case", .line = "POST /mcp HTTP/1.1", .headers = "Origin: https://APP.club-team.example.net\r\n",
     .body_bytes = POST_BODY},
    {.name = "origin_prefix", .line = "POST /mcp HTTP/1.1", .headers = "Origin: https://app.club-team.example\r\n",
     .body_bytes = POST_BODY},
    {.name = "origin_port", .line = "POST /mcp HTTP/1.1", .headers = "Origin: https://app.club-team.example.net:443\r\n",
     .body_bytes = POST_BODY},
    {.name = "origin_null", .line = "POST /mcp HTTP/1.1", .headers = "Origin: null\r\n", .body_bytes = POST_BODY},
    {.name = "origin_empty", .line = "POST /mcp HTTP/1.1", .headers = "Origin:\r\n", .body_bytes = POST_BODY},
    {.name = "origin_good_then_bad", .line = "POST /mcp HTTP/1.1",
     .headers = "Origin: https://app.club-team.example.net\r\nOrigin: https://evil.example.com\r\n",
     .body_bytes = POST_BODY},
    {.name = "origin_bad_then_good", .line = "POST /mcp HTTP/1.1",
     .headers = "Origin: https://evil.example.com\r\nOrigin: https://app.club-team.example.net\r\n",
     .body_bytes = POST_BODY},
    {.name = "origin_good_other_path", .line = "POST /other HTTP/1.1", .headers = "Origin: https://app.club-team.example.net\r\n",
     .body_bytes = POST_BODY},
    {.name = "origin_bad_other_path", .line = "GET /other HTTP/1.1", .headers = "Origin: https://evil.example.com\r\n", .no_length = 1},
    {.name = "origin_bad_get", .line = "GET /mcp HTTP/1.1", .headers = "Origin: https://evil.example.com\r\n", .no_length = 1},
    {.name = "bare_line_feed", .line = "POST /mcp HTTP/1.1", .headers = "X-Bad: 1\n", .body_bytes = POST_BODY},
    {.name = "no_host", .line = "POST /mcp HTTP/1.1", .no_host = 1, .body_bytes = POST_BODY},
    {.name = "post_without_length", .line = "POST /mcp HTTP/1.1", .no_length = 1},
    {.name = "coding_gzip", .line = "POST /mcp HTTP/1.1", .headers = "Transfer-Encoding: gzip\r\n", .no_length = 1},
    {.name = "version_two", .line = "POST /mcp HTTP/2.0", .body_bytes = POST_BODY},
    {.name = "head_too_large", .line = "POST /mcp HTTP/1.1", .pad_bytes = 8200, .body_bytes = POST_BODY},
    {.name = "headers_too_many", .line = "POST /mcp HTTP/1.1", .extra_lines = 48, .body_bytes = POST_BODY},
    {.name = "body_at_cap", .line = "POST /mcp HTTP/1.1", .body_bytes = 61440},
    {.name = "body_past_cap", .line = "POST /mcp HTTP/1.1", .body_bytes = 61441},
    {.name = "body_at_old_cap", .line = "POST /mcp HTTP/1.1", .body_bytes = 65536},
    {.name = "body_past_old_cap", .line = "POST /mcp HTTP/1.1", .body_bytes = 65537},
    {.name = "chunked_at_cap", .line = "POST /mcp HTTP/1.1", .body_bytes = 61440, .chunked = 1},
    {.name = "chunked_past_cap", .line = "POST /mcp HTTP/1.1", .body_bytes = 61441, .chunked = 1},
    {.name = "cut_and_done", .line = "POST /mcp HTTP/1.1", .body_bytes = POST_BODY, .cut = 10, .peer_done = 1},
    {.name = "cut", .line = "POST /mcp HTTP/1.1", .body_bytes = POST_BODY, .cut = 10},
    {.name = "full_buffer", .line = "POST /mcp HTTP/1.1", .body_bytes = 4000, .capacity = 2048},
    {.name = "mcp_headers_at_cap", .line = "POST /mcp HTTP/1.1", .mcp_bytes = {1000, 1328, 1000}, .body_bytes = POST_BODY},
    {.name = "mcp_headers_past_cap", .line = "POST /mcp HTTP/1.1", .mcp_bytes = {1000, 1329, 1000},
     .body_bytes = POST_BODY},
    {.name = "mcp_method_past_cap", .line = "POST /mcp HTTP/1.1", .mcp_bytes = {0, 3329, 0}, .body_bytes = POST_BODY},
    {.name = "mcp_method_at_cap", .line = "POST /mcp HTTP/1.1", .mcp_bytes = {0, 3328, 0}, .body_bytes = POST_BODY},
    {.name = "mcp_headers_short", .line = "POST /mcp HTTP/1.1", .mcp_bytes = {10, 11, 12}, .body_bytes = POST_BODY},
    {.name = "token_empty_value", .line = "POST /mcp HTTP/1.1", .headers = "Cf-Access-Jwt-Assertion:\r\n",
     .body_bytes = POST_BODY},
    {.name = "mcp_headers_empty", .line = "POST /mcp HTTP/1.1",
     .headers = "MCP-Protocol-Version:\r\nMcp-Method:\r\nMcp-Name:\r\n", .body_bytes = POST_BODY},
    {.name = "body_empty", .line = "POST /mcp HTTP/1.1", .body_bytes = 0},
    {.name = "get_with_body", .line = "GET /mcp HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "percent_path", .line = "POST /mcp%2F HTTP/1.1", .body_bytes = POST_BODY},
    {.name = "version_one_zero", .line = "POST /mcp HTTP/1.0", .no_host = 1, .body_bytes = POST_BODY},
    {.name = "nothing_and_done", .line = "POST /mcp HTTP/1.1", .body_bytes = POST_BODY, .cut = 65535, .peer_done = 1},
    {.name = "control_bytes", .line = "\x01\x02 /mcp HTTP/1.1", .body_bytes = POST_BODY},
};

const size_t edgekit_form_count = sizeof edgekit_forms / sizeof edgekit_forms[0];

size_t edgekit_token_cases(edgekit_case *cases, size_t room) {
    size_t total = (size_t)FIRST_FORMS * EDGEKIT_TOKENS * EDGEKIT_UNSYNCED * MODES;
    size_t count = 0;
    for (size_t index = 0; index < total && count < room; index++) {
        uint8_t mode = (uint8_t)(index % MODES + 1);
        uint8_t variant = (uint8_t)(index / MODES % EDGEKIT_UNSYNCED);
        uint8_t token = (uint8_t)(index / MODES / EDGEKIT_UNSYNCED % EDGEKIT_TOKENS);
        uint8_t form = (uint8_t)(index / MODES / EDGEKIT_UNSYNCED / EDGEKIT_TOKENS);
        cases[count++] = (edgekit_case){form, token, variant, mode};
    }
    return count;
}

size_t edgekit_request_cases(edgekit_case *cases, size_t room) {
    static const uint8_t tokens[REQUEST_TOKENS] = {EDGEKIT_NONE, EDGEKIT_PERSON, EDGEKIT_PERSON_BAD};
    static const uint8_t variants[REQUEST_VARIANTS] = {EDGEKIT_NORMAL, EDGEKIT_UNSYNCED};
    size_t total = edgekit_form_count * REQUEST_TOKENS * REQUEST_VARIANTS * MODES;
    size_t count = 0;
    for (size_t index = 0; index < total && count < room; index++) {
        uint8_t mode = (uint8_t)(index % MODES + 1);
        uint8_t variant = variants[index / MODES % REQUEST_VARIANTS];
        uint8_t token = tokens[index / MODES / REQUEST_VARIANTS % REQUEST_TOKENS];
        uint8_t form = (uint8_t)(index / MODES / REQUEST_VARIANTS / REQUEST_TOKENS);
        cases[count++] = (edgekit_case){form, token, variant, mode};
    }
    return count;
}

edgekit_case edgekit_named(const char *form, edgekit_token token, edgekit_variant variant, uint8_t mode) {
    edgekit_case item = {UINT8_MAX, (uint8_t)token, (uint8_t)variant, mode};
    for (uint8_t index = 0; index < edgekit_form_count; index++) {
        if (strcmp(edgekit_forms[index].name, form) == 0) {
            item.form = index;
        }
    }
    return item;
}
