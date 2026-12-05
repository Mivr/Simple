#include "tools/bench/perf/src/perf_internal.h"
#include "tools/parity/new/src/new_internal.h"

static const char request_head[] =
    "POST /mcp HTTP/1.1\r\nHost: localhost\r\nContent-Type: application/json\r\n"
    "Accept: application/json, text/event-stream\r\nMCP-Protocol-Version: 2025-11-25\r\n";
static const char identity_head[] = "Cf-Access-Jwt-Assertion: ";
static const char call_head[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"tools/call\",\"params\":{\"name\":\"";
static const char call_middle[] = "\",\"arguments\":";
static const char call_tail[] = "}}";

static core_str_t literal(const char *text) {
    return core_str_from_cstr(text);
}

static bool call_arguments(parity_new_runner *runner, const case_call *call, core_str_t *family, core_str_t *arguments) {
    core_buf_t substituted;
    core_buf_t with_action;
    if (call->form != CASE_FORM_ACTION || !core_buf_init(&substituted, runner->substituted, sizeof runner->substituted) ||
        !case_substitute(runner->file, &runner->values, call->arguments, &substituted)) {
        return false;
    }
    if (!core_buf_init(&with_action, runner->arguments, sizeof runner->arguments) ||
        !new_with_action(case_text(runner->file, call->action), core_buf_str(&substituted), &with_action)) {
        return false;
    }
    *family = case_text(runner->file, call->family);
    *arguments = core_buf_str(&with_action);
    return true;
}

static bool put_identity(const case_file *file, const case_call *call, core_buf_t *out) {
    core_str_t value = case_text(file, call->who);
    if (call->credential == CASE_AS_NONE) {
        return true;
    }
    if (call->credential == CASE_AS_TOKEN && !new_token(value, &value)) {
        return false;
    }
    core_buf_put_str(out, literal(identity_head));
    core_buf_put_str(out, value);
    core_buf_put_str(out, literal("\r\n"));
    return true;
}

bool perf_request_build(parity_new_runner *runner, const case_call *call, core_buf_t *out) {
    core_str_t family;
    core_str_t arguments;
    if (!call_arguments(runner, call, &family, &arguments)) {
        return false;
    }
    core_buf_put_str(out, literal(request_head));
    if (!put_identity(runner->file, call, out)) {
        return false;
    }
    core_buf_put_str(out, literal("Content-Length: "));
    core_buf_put_u64(out, sizeof call_head + family.len + sizeof call_middle + arguments.len + sizeof call_tail - 3u);
    core_buf_put_str(out, literal("\r\n\r\n"));
    core_buf_put_str(out, literal(call_head));
    core_buf_put_str(out, family);
    core_buf_put_str(out, literal(call_middle));
    core_buf_put_str(out, arguments);
    core_buf_put_str(out, literal(call_tail));
    return !core_buf_overflow(out);
}
