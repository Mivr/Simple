#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/root/tests/kit.h"
#include "lib/base/core/buf.h"
#include "systems/demo_tally/counts/counter/counter.h"

hostsim kit_sim;

static char tool_body[KIT_BODY_BYTES];
static char raw_request[KIT_BODY_BYTES * 2];

bool kit_bare(const root_config *config) {
    return kit_bare_with(config, NULL);
}

bool kit_bare_with(const root_config *config, const char *credentials) {
    hostsim_config given = {.root = config, .credentials = credentials};
    return hostsim_init(&kit_sim, &given);
}

bool demo_root_kit_init(const root_config *config) {
    return kit_bare(config) && hostsim_serve_keys(&kit_sim) == 1;
}

bool kit_serving(const root_config *config) {
    return demo_root_kit_init(config) && hostsim_start(&kit_sim) == HOSTSIM_RUNNING && kit_quiet();
}

bool kit_quiet(void) {
    return hostsim_quiesce(&kit_sim) == HOSTSIM_RUNNING;
}

bool kit_stopped(void) {
    return hostsim_stop(&kit_sim) == ROOT_EXIT_OK;
}

uint32_t demo_root_kit_post(uint64_t at_ms, const char *path, const char *token_name, const char *body) {
    hostsim_request request = {.body = core_str_from_cstr(body)};
    if (path != NULL) request.path = core_str_from_cstr(path);
    if (token_name != NULL) request.token = hostsim_token(token_name);
    return hostsim_post(&kit_sim, at_ms, &request);
}

uint32_t kit_call(uint64_t at_ms, const char *body) {
    return demo_root_kit_post(at_ms, NULL, "caller01", body);
}

const char *kit_tool_body(const char *action, const char *arguments) {
    core_buf_t text;
    memset(tool_body, 0, sizeof tool_body);
    if (!core_buf_init(&text, tool_body, sizeof tool_body - 1u)) return "";
    core_buf_put_str(&text, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":"));
    core_buf_put_str(&text, core_str_from_cstr("{\"name\":\"counter\",\"arguments\":{\"action\":\""));
    core_buf_put_str(&text, core_str_from_cstr(action));
    core_buf_put_char(&text, '"');
    if (arguments[0] != '\0') core_buf_put_char(&text, ',');
    core_buf_put_str(&text, core_str_from_cstr(arguments));
    core_buf_put_str(&text, core_str_from_cstr("}}}"));
    return core_buf_overflow(&text) ? "" : tool_body;
}

uint32_t kit_tool(uint64_t at_ms, const char *action, const char *arguments) {
    return kit_call(at_ms, kit_tool_body(action, arguments));
}

bool kit_answer_has(uint32_t client, const char *text) {
    core_str_t answer = hostsim_answer_of(&kit_sim, client);
    return answer.len > 0 && core_str_find(answer, core_str_from_cstr(text)) != CORE_NPOS;
}

uint32_t kit_answers_in(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&kit_sim, client);
    core_str_t mark = core_str_from_cstr("HTTP/1.1 ");
    uint32_t found = 0;
    while (answer.len > 0) {
        size_t offset = core_str_find(answer, mark);
        if (offset == CORE_NPOS) break;
        found++;
        answer = (core_str_t){answer.ptr + offset + mark.len, answer.len - offset - mark.len};
    }
    return found;
}

uint16_t kit_status_of(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&kit_sim, client);
    uint16_t status = 0;
    if (answer.len < 12 || !core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 "))) return 0;
    for (size_t index = 9; index < 12; index++) {
        if (answer.ptr[index] < '0' || answer.ptr[index] > '9') return 0;
        status = (uint16_t)(status * 10u + (uint16_t)(answer.ptr[index] - '0'));
    }
    return status;
}

uint32_t demo_root_kit_said(const char *text) {
    return hostsim_said(&kit_sim, text);
}

static const void *state_named(uint16_t system, const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&kit_sim, system, name, &found);
    return found == bytes ? state : NULL;
}

const signin_store *kit_keys(void) {
    return state_named(KIT_FRONT, "signin.keys", sizeof(signin_store));
}

const counts_members_book *kit_members(void) {
    return state_named(KIT_TALLY, "counts.members", sizeof(counts_members_book));
}

int64_t kit_total(uint32_t counter) {
    const counter_totals *totals = state_named(KIT_TALLY, "counts.totals", sizeof(counter_totals));
    if (totals == NULL || counter == 0 || counter > COUNTS_COUNTERS) return INT64_MIN;
    return totals->total[counter - 1u];
}

bool kit_answered(uint32_t client, const char *body, const char *text, bool is_error) {
    core_str_t want = kit_oracle(body, text, is_error);
    core_str_t got = hostsim_body_of(&kit_sim, client);
    if (want.len == 0 || kit_status_of(client) != kit_oracle_status()) return false;
    return core_str_eq(want, got) && kit_answers_in(client) == 1;
}

bool kit_tool_answered(uint32_t client, const char *action, const char *arguments, const char *text) {
    const char *body = kit_tool_body(action, arguments);
    bool is_error = core_str_find(core_str_from_cstr(text), core_str_from_cstr("Counter ")) != 0;
    return kit_answered(client, body, text, is_error);
}

uint32_t demo_root_kit_get(uint64_t at_ms, const char *path) {
    core_buf_t text;
    if (!core_buf_init(&text, raw_request, sizeof raw_request)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("GET "));
    core_buf_put_str(&text, core_str_from_cstr(path));
    core_buf_put_str(&text, core_str_from_cstr(" HTTP/1.1\r\nHost: 127.0.0.1\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token("caller01"));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    if (core_buf_overflow(&text)) return 0;
    return hostsim_client_at(&kit_sim, at_ms, raw_request, (uint32_t)core_buf_len(&text));
}
