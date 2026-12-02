#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/httproute/tests/routekit.h"

enum { RAW_ROOM = 8192, ANSWER_ROOM = 512, BODY_MAX = 65536 };

static const char legacy_call[] =
    "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"invented_tool\",\"arguments\":{}}}";

static const core_str_t today_origins[] = {{"https://client.example", 22}, {"https://other.example", 21}};
static const httproute_row mcp_rows[] = {{{"/mcp", 4}, ROUTEKIT_POST_ONLY, 1, {0}}};
static const httproute_table mcp_table = {mcp_rows, 1, {0}};

static char request_text[RAW_ROOM];
static char parsed_bytes[RAW_ROOM];
static httpsrv_req_t parsed_request;
static char answer_bytes[ANSWER_ROOM];
static uint16_t last_row;

routekit_rules routekit_today(void) {
    return (routekit_rules){today_origins, 2, &mcp_table};
}

const httproute_table *routekit_mcp_table(void) {
    return &mcp_table;
}

const char *routekit_request(const char *method, const char *target, const char *headers) {
    core_buf_t text;
    if (!core_buf_init(&text, request_text, sizeof request_text)) {
        return "";
    }
    core_buf_put_str(&text, core_str_from_cstr(method));
    core_buf_put_char(&text, ' ');
    core_buf_put_str(&text, core_str_from_cstr(target));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(headers));
    core_buf_put_str(&text, core_str_from_cstr("Content-Length: "));
    core_buf_put_u64(&text, sizeof legacy_call - 1u);
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(legacy_call));
    return core_buf_overflow(&text) ? "" : core_buf_cstr(&text);
}

const char *routekit_post(const char *headers) {
    return routekit_request("POST", "/mcp", headers);
}

const httpsrv_req_t *routekit_parse(const char *raw) {
    size_t len = strlen(raw);
    size_t consumed = 0;
    if (len > sizeof parsed_bytes) {
        return NULL;
    }
    memcpy(parsed_bytes, raw, len);
    if (httpsrv_parse(parsed_bytes, len, BODY_MAX, &parsed_request, &consumed) != HTTPSRV_DONE) {
        return NULL;
    }
    return &parsed_request;
}

static core_str_t method_token(const char *raw) {
    const char *space = strchr(raw, ' ');
    return (core_str_t){raw, space == NULL ? strlen(raw) : (size_t)(space - raw)};
}

uint16_t routekit_decide(const routekit_rules *rules, const char *raw) {
    const httpsrv_req_t *request = routekit_parse(raw);
    core_str_t origin;
    httproute_rc decision;
    if (request == NULL) {
        return ROUTEKIT_UNPARSED;
    }
    origin = httpsrv_header(request, core_str_from_cstr("Origin"));
    if (!httproute_origin(rules->origins, rules->origin_count, origin)) {
        return 403;
    }
    decision = httproute_match(rules->table, request->path, httproute_verb_of(method_token(raw)), &last_row);
    if (decision == HTTPROUTE_NO_PATH) {
        return 404;
    }
    return decision == HTTPROUTE_NO_VERB ? 405 : ROUTEKIT_SERVED;
}

uint16_t routekit_last_row(void) {
    return last_row;
}

core_str_t routekit_written(uint16_t status, uint8_t allow_verbs) {
    core_buf_t answer;
    if (!core_buf_init(&answer, answer_bytes, sizeof answer_bytes) || !httproute_write_bare(status, allow_verbs, &answer)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&answer);
}

core_str_t routekit_json_written(uint16_t status, core_str_t body) {
    core_buf_t answer;
    if (!core_buf_init(&answer, answer_bytes, sizeof answer_bytes) || !httproute_write_json(status, body, &answer)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&answer);
}

core_str_t routekit_frame_method(const char *raw) {
    const httpsrv_req_t *request = routekit_parse(raw);
    if (request == NULL) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){parsed_bytes, (size_t)(request->target.ptr - parsed_bytes) - 1u};
}

bool routekit_is(core_str_t text, const char *want) {
    return text.ptr != NULL && core_str_eq(text, core_str_from_cstr(want));
}
