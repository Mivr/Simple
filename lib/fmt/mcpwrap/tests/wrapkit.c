#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { ID_MEASURE = 600 };

bool wrapkit_admission(size_t toolset, size_t tool, core_buf_t *text);
unsigned wrapkit_note_admission(void);

static const char bad_id_answer[] = "{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32600,\"message\":\"Invalid Request\"}}";

static _Alignas(64) unsigned char one_arena_memory[WRAPKIT_ARENA];
static char one_text_memory[WRAPKIT_TEXT];
static char one_body_memory[WRAPKIT_TODAY_BODY];
static _Alignas(64) unsigned char two_arena_memory[WRAPKIT_ARENA];
static char two_text_memory[WRAPKIT_TEXT];
static char two_body_memory[WRAPKIT_TODAY_BODY];
static char two_args_memory[WRAPKIT_ARGS];
static char two_id_memory[WRAPKIT_ID];
static _Alignas(64) unsigned char elsewhere_arena_memory[WRAPKIT_ARENA];
static char elsewhere_text_memory[WRAPKIT_TEXT];

static size_t arena_size = WRAPKIT_ARENA;
static size_t text_size = WRAPKIT_TEXT;
static size_t body_size = WRAPKIT_BODY;
static unsigned admissions;
static bool view_filled;
static mcpwrap_server view;
static wrapkit_scratch scratch;
static core_arena_t one_arena;
static core_buf_t one_text;
static core_buf_t one_body;
static wrapkit_answer one_answer;
static wrapkit_answer two_answer;
static mcpwrap_rc last_route = MCPWRAP_FAILED;

static core_str_t text_or_absent(const char *chars) {
    return chars == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(chars);
}

mcp_in_t wrapkit_in(const char *version, const char *method, const char *name, const char *body) {
    mcp_in_t request = {text_or_absent(version), text_or_absent(method), text_or_absent(name), text_or_absent(body)};
    return request;
}

void wrapkit_sizes(size_t arena, size_t text, size_t body) {
    arena_size = arena <= WRAPKIT_ARENA ? arena : WRAPKIT_ARENA;
    text_size = text <= WRAPKIT_TEXT ? text : WRAPKIT_TEXT;
    body_size = body <= WRAPKIT_TODAY_BODY ? body : WRAPKIT_TODAY_BODY;
}

void wrapkit_section_sizes(void) { wrapkit_sizes(WRAPKIT_ARENA, WRAPKIT_TEXT, WRAPKIT_BODY); }

unsigned wrapkit_note_admission(void) { return ++admissions; }

unsigned wrapkit_admissions(void) { return admissions; }

mcpwrap_server *wrapkit_view(void) {
    if (!view_filled) {
        wrapkit_fill_view(&view, wrapkit_oracle());
        view_filled = true;
    }
    return &view;
}

wrapkit_scratch *wrapkit_fresh_scratch(void) {
    bool ready = core_arena_init(&scratch.arena, two_arena_memory, arena_size) &&
                 core_buf_init(&scratch.text, two_text_memory, text_size) &&
                 core_buf_init(&scratch.body, two_body_memory, body_size) &&
                 core_buf_init(&scratch.args, two_args_memory, sizeof two_args_memory) &&
                 core_buf_init(&scratch.id_text, two_id_memory, sizeof two_id_memory);
    scratch.out = (mcpwrap_out){&scratch.arena, &scratch.text, &scratch.body, &scratch.args, &scratch.id_text, {0, false},
                                0, 0, 0, 0};
    return ready ? &scratch : NULL;
}

static void one_pass(const mcp_in_t *request) {
    mcp_out_t status = {0, false};
    bool ready = core_arena_init(&one_arena, one_arena_memory, arena_size) &&
                 core_buf_init(&one_text, one_text_memory, text_size) &&
                 core_buf_init(&one_body, one_body_memory, body_size);
    bool returned = ready && mcp_handle(wrapkit_oracle(), request, &one_arena, &one_text, &one_body, &status);
    one_answer = (wrapkit_answer){returned, status, core_buf_str(&one_body)};
}

static bool admitted_elsewhere(const mcpwrap_out *out, core_buf_t *text, mcpwrap_reply *reply) {
    bool admitted = wrapkit_admission(out->toolset, out->tool, text);
    if (core_buf_overflow(text)) {
        reply->failed = 1;
        return false;
    }
    if (!admitted) {
        reply->is_error = 1;
        reply->text = core_buf_str(text);
    }
    return admitted;
}

static void work_elsewhere(const mcpwrap_out *out, mcpwrap_reply *reply) {
    core_buf_t text;
    core_arena_t arena;
    const json_value_t *args = NULL;
    const mcp_toolset_t *toolset = &wrapkit_oracle()->toolsets[out->toolset];
    bool is_error = false;
    if (!core_buf_init(&text, elsewhere_text_memory, text_size) || !admitted_elsewhere(out, &text, reply) ||
        !core_buf_init(&text, elsewhere_text_memory, text_size)) {
        return;
    }
    if (!core_arena_init(&arena, elsewhere_arena_memory, sizeof elsewhere_arena_memory) ||
        json_parse(&arena, core_buf_str(out->args), NULL, &args, NULL) != JSON_OK ||
        !toolset->tools[out->tool].call(toolset->ctx, args, &text, &is_error) || core_buf_overflow(&text)) {
        reply->failed = 1;
        return;
    }
    reply->is_error = is_error ? 1 : 0;
    reply->text = core_buf_str(&text);
}

static void answer_call(const mcp_in_t *request, wrapkit_scratch *work) {
    mcpwrap_reply reply;
    memset(&reply, 0, sizeof reply);
    work_elsewhere(&work->out, &reply);
    reply.headers = *request;
    reply.id = core_buf_str(&work->id_text);
    reply.family = work->out.family;
    reply.action = work->out.action;
    if (!core_buf_init(&work->text, two_text_memory, text_size) || !core_buf_init(&work->body, two_body_memory, body_size) ||
        !core_buf_init(&work->args, two_args_memory, sizeof two_args_memory)) {
        two_answer = (wrapkit_answer){false, {0, false}, {NULL, 0}};
        return;
    }
    bool returned = mcpwrap_answer(wrapkit_view(), &reply, &work->out);
    two_answer = (wrapkit_answer){returned, work->out.status, core_buf_str(&work->body)};
}

static void two_pass(const mcp_in_t *request) {
    wrapkit_scratch *work = wrapkit_fresh_scratch();
    if (work == NULL) {
        two_answer = (wrapkit_answer){false, {0, false}, {NULL, 0}};
        return;
    }
    last_route = mcpwrap_route(wrapkit_view(), request, &work->out);
    if (last_route == MCPWRAP_CALL) {
        answer_call(request, work);
        return;
    }
    two_answer = (wrapkit_answer){last_route != MCPWRAP_FAILED, work->out.status, core_buf_str(&work->body)};
}

static bool same_answer(wrapkit_answer left, wrapkit_answer right) {
    return left.returned == right.returned && left.status.status == right.status.status &&
           left.status.has_body == right.status.has_body && core_str_eq(left.body, right.body);
}

core_str_t wrapkit_bad_id_answer(void) { return (core_str_t){bad_id_answer, sizeof bad_id_answer - 1u}; }

bool wrapkit_body_is(wrapkit_answer answer, const char *want) {
    return core_str_eq(answer.body, core_str_from_cstr(want));
}

size_t wrapkit_id_text_length(core_str_t body) {
    static char storage[ID_MEASURE];
    core_buf_t measure;
    core_arena_t arena;
    const json_value_t *root = NULL;
    if (!core_buf_init(&measure, storage, sizeof storage) ||
        !core_arena_init(&arena, elsewhere_arena_memory, sizeof elsewhere_arena_memory) ||
        json_parse(&arena, body, NULL, &root, NULL) != JSON_OK) {
        return 0;
    }
    if (!json_write(&measure, json_obj_get(root, core_str_from_cstr("id")))) {
        return core_buf_overflow(&measure) ? SIZE_MAX : 0;
    }
    return core_buf_len(&measure);
}

static bool is_bad_id(wrapkit_answer answer) {
    return answer.returned && answer.status.status == 400 && answer.status.has_body &&
           core_str_eq(answer.body, wrapkit_bad_id_answer());
}

wrapkit_verdict wrapkit_compare(const mcp_in_t *request) {
    unsigned before = admissions;
    bool resolved = false;
    one_pass(request);
    resolved = admissions != before;
    two_pass(request);
    if (core_arena_used(&one_arena) != 0 || core_arena_used(&scratch.arena) != 0) {
        return WRAPKIT_DIFFERENT;
    }
    if (resolved && wrapkit_id_text_length(request->body) > MCPWRAP_ID_MAX) {
        return is_bad_id(two_answer) ? WRAPKIT_SAME_BUT_BAD_ID : WRAPKIT_DIFFERENT;
    }
    return same_answer(one_answer, two_answer) ? WRAPKIT_SAME : WRAPKIT_DIFFERENT;
}

wrapkit_answer wrapkit_one_pass(void) { return one_answer; }

wrapkit_answer wrapkit_two_pass(void) { return two_answer; }

mcpwrap_rc wrapkit_routed(void) { return last_route; }
