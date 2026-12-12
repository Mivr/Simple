#include "apps/club/app/club_app.h"
#include "tools/parity/new/src/new_internal.h"

enum { BODY_PARTS = 5 };

static const char request_head[] =
    "POST /mcp HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\n"
    "Accept: application/json, text/event-stream\r\nMCP-Protocol-Version: 2025-11-25\r\n";
static const char identity_head[] = "Cf-Access-Jwt-Assertion: ";
static const char call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"";
static const char call_middle[] = "\",\"arguments\":";
static const char call_tail[] = "}}";
static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/list\",\"params\":{}}";
static const char initialize_body[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-11-25\","
    "\"capabilities\":{},\"clientInfo\":{\"name\":\"parity\",\"version\":\"1\"}}}";
static const char action_head[] = "{\"action\":\"";

typedef struct body_parts {
    core_str_t part[BODY_PARTS];
    size_t count;
} body_parts;

static core_str_t literal(const char *text) {
    return core_str_from_cstr(text);
}

static void body_of(const new_ask *ask, body_parts *body) {
    if (ask->kind == NEW_ASK_CALL) {
        *body = (body_parts){{literal(call_head), ask->name, literal(call_middle), ask->arguments, literal(call_tail)},
                             BODY_PARTS};
        return;
    }
    body->part[0] = literal(ask->kind == NEW_ASK_TOOLS_LIST ? list_body : initialize_body);
    body->count = 1;
}

static bool put_identity(const new_ask *ask, core_buf_t *out) {
    core_str_t value = ask->who;
    if (ask->credential == CASE_AS_NONE) {
        return true;
    }
    if (ask->credential == CASE_AS_TOKEN && !new_token(ask->who, &value)) {
        return false;
    }
    core_buf_put_str(out, literal(identity_head));
    core_buf_put_str(out, value);
    core_buf_put_str(out, literal("\r\n"));
    return true;
}

static parity_new_rc build_request(const new_ask *ask, core_buf_t *out) {
    body_parts body;
    size_t length = 0;
    body_of(ask, &body);
    for (size_t index = 0; index < body.count; index++) {
        length += body.part[index].len;
    }
    core_buf_put_str(out, literal(request_head));
    if (!put_identity(ask, out)) {
        return PARITY_NEW_E_TOKEN;
    }
    core_buf_put_str(out, literal("Content-Length: "));
    core_buf_put_u64(out, length);
    core_buf_put_str(out, literal("\r\n\r\n"));
    for (size_t index = 0; index < body.count; index++) {
        core_buf_put_str(out, body.part[index]);
    }
    return core_buf_overflow(out) ? PARITY_NEW_E_FULL : PARITY_NEW_OK;
}

static void recycle_clients(parity_new_runner *runner) {
    hostsim *sim = &runner->sim;
    for (uint32_t client = 1; client <= sim->client_count; client++) {
        if (!hostsim_settled(sim, client)) {
            return;
        }
    }
    if (sim->client_count > 0) {
        runner->counts.recycled++;
    }
    sim->client_count = 0;
}

static uint32_t deliver(parity_new_runner *runner, size_t length) {
    hostsim *sim = &runner->sim;
    uint64_t now = hostsim_now(sim);
    uint32_t taken = length < HOSTSIM_REQUEST_BYTES ? (uint32_t)length : HOSTSIM_REQUEST_BYTES;
    uint32_t client;
    recycle_clients(runner);
    client = hostsim_client_at(sim, now, runner->request, taken);
    if (client != 0 && taken < length) {
        (void)hostsim_client_end(sim, client, now);
    }
    runner->counts.requests++;
    return client;
}

static parity_new_rc answer_of(parity_new_runner *runner, uint32_t client, bool tool_call, bool *is_error) {
    core_str_t answer = hostsim_answer_of(&runner->sim, client);
    if (!hostsim_settled(&runner->sim, client)) {
        return PARITY_NEW_E_SETTLE;
    }
    if (!core_arena_init(&runner->arena, runner->json_memory, sizeof runner->json_memory) ||
        !core_buf_init(&runner->text, runner->text_room, sizeof runner->text_room)) {
        return PARITY_NEW_E_ARG;
    }
    *is_error = parity_new_reply(answer, tool_call, &runner->arena, &runner->text);
    return core_buf_overflow(&runner->text) ? PARITY_NEW_E_FULL : PARITY_NEW_OK;
}

static parity_new_rc settle_for(parity_new_runner *runner, uint32_t client) {
    parity_new_rc result = new_settle(runner);
    if (result != PARITY_NEW_OK || !hostsim_asked(&runner->sim) || hostsim_settled(&runner->sim, client)) return result;
    return new_settle_chasing(runner);
}

parity_new_rc new_ask_server(parity_new_runner *runner, const new_ask *ask, bool *is_error) {
    core_buf_t out;
    uint32_t client;
    parity_new_rc result;
    if (!core_buf_init(&out, runner->request, sizeof runner->request)) {
        return PARITY_NEW_E_ARG;
    }
    result = build_request(ask, &out);
    if (result != PARITY_NEW_OK) {
        return result;
    }
    client = deliver(runner, core_buf_len(&out));
    if (client == 0) {
        return PARITY_NEW_E_SETTLE;
    }
    result = settle_for(runner, client);
    return result == PARITY_NEW_OK ? answer_of(runner, client, ask->kind == NEW_ASK_CALL, is_error) : result;
}

bool new_resolve_tool(core_str_t tool, core_str_t *family, core_str_t *action) {
    for (uint16_t table = 0; table < CLUB_TABLES; table++) {
        const declare_table *rows = club_tables[table];
        for (uint16_t row = 0; row < rows->action_count; row++) {
            const declare_action *found = &rows->actions[row];
            if (core_str_eq(core_str_from_cstr(found->tool), tool)) {
                *family = core_str_from_cstr(found->family);
                *action = core_str_from_cstr(found->name);
                return true;
            }
        }
    }
    return false;
}

bool new_with_action(core_str_t action, core_str_t arguments, core_buf_t *out) {
    if (arguments.len == 0 || arguments.ptr[0] != '{') {
        core_buf_put_str(out, arguments);
        return !core_buf_overflow(out);
    }
    core_buf_put_str(out, literal(action_head));
    core_buf_put_str(out, action);
    if (core_str_eq(arguments, literal("{}"))) {
        core_buf_put_str(out, literal("\"}"));
    } else {
        core_buf_put_str(out, literal("\","));
        core_buf_put_str(out, (core_str_t){arguments.ptr + 1, arguments.len - 1u});
    }
    return !core_buf_overflow(out);
}
