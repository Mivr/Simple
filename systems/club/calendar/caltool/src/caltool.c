#include "systems/club/calendar/caltool/caltool.h"

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/club/calendar/caltool/src/caltool_impl.h"

static const char message_unavailable[] = "the calendar is not available";
static const char message_invalid_text[] = "the calendar holds text that is not valid UTF-8";

static bool tool_error(core_buf_t *text, bool *is_error, core_str_t message) {
    core_buf_put_str(text, message);
    *is_error = true;
    return !core_buf_overflow(text);
}

static bool run_query(const caltool_ctx_t *ctx, const caltool_query_t *q, core_buf_t *text, bool *is_error) {
    const cal_entry_t *events[CALTOOL_LIMIT_MAX];
    size_t count = cal_upcoming(ctx->cal, ctx->now_utc, q->brand, events, (size_t)q->limit);
    caltool_write_t rc = caltool_write_result(text, ctx->cal, ctx->now_utc, events, count);
    if (rc == CALTOOL_WRITE_INVALID_UTF8) {
        return tool_error(text, is_error, (core_str_t){message_invalid_text, sizeof message_invalid_text - 1u});
    }
    return rc == CALTOOL_WRITE_OK;
}

bool caltool_list_upcoming_events(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const caltool_ctx_t *c = ctx;
    caltool_query_t query;
    if (text == NULL || is_error == NULL) return false;
    *is_error = false;
    if (c == NULL || c->cal == NULL) {
        return tool_error(text, is_error, (core_str_t){message_unavailable, sizeof message_unavailable - 1u});
    }
    if (!caltool_parse_query(c->cal, args, &query, text)) {
        *is_error = true;
        return !core_buf_overflow(text);
    }
    return run_query(c, &query, text, is_error);
}
