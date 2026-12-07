#include <string.h>

#include "tools/parity/old/src/old_internal.h"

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

static void body_of(const old_ask *ask, body_parts *body) {
    if (ask->kind == OLD_ASK_CALL) {
        *body = (body_parts){{literal(call_head), ask->name, literal(call_middle), ask->arguments, literal(call_tail)},
                             BODY_PARTS};
        return;
    }
    body->part[0] = literal(ask->kind == OLD_ASK_TOOLS_LIST ? list_body : initialize_body);
    body->count = 1;
}

static bool put_identity(const old_ask *ask, core_buf_t *out) {
    core_str_t value = ask->who;
    if (ask->credential == CASE_AS_NONE) {
        return true;
    }
    if (ask->credential == CASE_AS_TOKEN && !old_token(ask->who, &value)) {
        return false;
    }
    core_buf_put_str(out, literal(identity_head));
    core_buf_put_str(out, value);
    core_buf_put_str(out, literal("\r\n"));
    return true;
}

static parity_old_rc build_request(const old_ask *ask, core_buf_t *out) {
    body_parts body;
    size_t length = 0;
    body_of(ask, &body);
    for (size_t index = 0; index < body.count; index++) {
        length += body.part[index].len;
    }
    core_buf_put_str(out, literal(request_head));
    if (!put_identity(ask, out)) {
        return PARITY_OLD_E_TOKEN;
    }
    core_buf_put_str(out, literal("Content-Length: "));
    core_buf_put_u64(out, length);
    core_buf_put_str(out, literal("\r\n\r\n"));
    for (size_t index = 0; index < body.count; index++) {
        core_buf_put_str(out, body.part[index]);
    }
    return core_buf_overflow(out) ? PARITY_OLD_E_FULL : PARITY_OLD_OK;
}

static app_serve_t deliver(parity_old_runner *runner, size_t length, core_str_t *reply) {
    ports_wall_t wall = simclock_wall_port(&runner->clock);
    size_t taken = length < APP_INBOX_CAP ? length : APP_INBOX_CAP;
    app_serve_t kind;
    memcpy(app_inbox(&runner->app), runner->request, taken);
    kind = app_serve(&runner->app, taken, false, wall, reply);
    if (kind == APP_NEED_MORE && taken == length) {
        kind = app_serve(&runner->app, taken, true, wall, reply);
    }
    return kind;
}

static parity_old_rc after_call(parity_old_runner *runner, const old_ask *ask) {
    if (ask->kind == OLD_ASK_CALL && app_wrote(&runner->app)) {
        return old_tick(runner, false);
    }
    return old_settle(runner);
}

parity_old_rc old_ask_server(parity_old_runner *runner, const old_ask *ask, bool *is_error) {
    core_buf_t out;
    core_str_t reply = {NULL, 0};
    parity_old_rc result;
    if (!core_buf_init(&out, runner->request, sizeof runner->request)) {
        return PARITY_OLD_E_ARG;
    }
    result = build_request(ask, &out);
    if (result != PARITY_OLD_OK) {
        return result;
    }
    (void)deliver(runner, core_buf_len(&out), &reply);
    if (!core_arena_init(&runner->arena, runner->json_memory, sizeof runner->json_memory) ||
        !core_buf_init(&runner->text, runner->text_room, sizeof runner->text_room)) {
        return PARITY_OLD_E_ARG;
    }
    *is_error = parity_old_reply(reply, ask->kind == OLD_ASK_CALL, &runner->arena, &runner->text);
    return core_buf_overflow(&runner->text) ? PARITY_OLD_E_FULL : after_call(runner, ask);
}

bool old_resolve_tool(const app_t *app, core_str_t tool, core_str_t *family, core_str_t *action) {
    const mcp_server_t *server = &app->server_;
    for (size_t index = 0; index < server->n_families; index++) {
        const mcp_family_t *row = &server->families[index];
        for (size_t slot = 0; slot < row->n_actions; slot++) {
            if (core_str_eq(row->actions[slot].tool, tool)) {
                *family = row->name;
                *action = row->actions[slot].name;
                return true;
            }
        }
    }
    return false;
}

bool old_with_action(core_str_t action, core_str_t arguments, core_buf_t *out) {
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
