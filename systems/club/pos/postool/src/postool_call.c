#include "systems/club/pos/postool/src/postool_internal.h"

static const char unavailable[] = "the catalog is not available";

void postool_fail(postool_call_t *call, const char *message) {
    *call->is_error = true;
    core_buf_put_str(call->text, core_str_from_cstr(message));
}

size_t postool_written(const postool_call_t *call) {
    return core_buf_len(call->text) - call->start;
}

bool postool_line_fits(postool_call_t *call, size_t before, size_t left_after) {
    size_t limit = POSTOOL_TEXT_BUDGET;
    if (left_after > 0) limit -= POSTOOL_CLOSING_RESERVE;
    if (!core_buf_overflow(call->text) && postool_written(call) <= limit) return true;
    core_buf_truncate(call->text, before);
    return false;
}

static bool start_call(postool_call_t *call, void *ctx, core_buf_t *text, bool *is_error) {
    postool_ctx_t *bound = ctx;
    call->text = text;
    call->is_error = is_error;
    call->start = core_buf_len(text);
    call->env = bound == NULL ? NULL : &bound->env;
    call->keys = bound == NULL ? NULL : bound->keys;
    call->facts = bound == NULL ? NULL : bound->facts;
    call->catalog = club_slice(call->env, CLUB_SLICE_POS);
    if (call->catalog != NULL) return true;
    postool_fail(call, unavailable);
    return false;
}

bool postool_run(const postool_tool_t *tool, void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    postool_call_t call;
    postool_args_t parsed;
    if (text == NULL || is_error == NULL) return false;
    *is_error = false;
    if (start_call(&call, ctx, text, is_error)) {
        if (postool_parse(&tool->spec, args, &parsed, text)) {
            tool->run(&call, &parsed);
        } else {
            *is_error = true;
        }
    }
    return !core_buf_overflow(text);
}
