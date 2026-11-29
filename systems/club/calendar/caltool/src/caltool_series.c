#include <string.h>

#include "systems/club/calendar/caltool/src/caltool_impl.h"

enum {
    HEAD_MAX = 16,
    UPCOMING_DIGITS_MAX = 3,
    LINE_MAX = CAL_TEXT + 13 + UPCOMING_DIGITS_MAX + 7 + CALTOOL_UUID_TEXT + 1
};

_Static_assert(CAL_EVENTS_CAP < 1000, "an upcoming count has at most three digits");
_Static_assert(HEAD_MAX + CAL_SERIES_CAP * LINE_MAX <= CALTOOL_TEXT_BUDGET, "every series fits the text budget");

static bool comes_before(const cal_series_t *a, const cal_series_t *b) {
    int by_name = memcmp(a->name, b->name, sizeof a->name);
    if (by_name != 0) return by_name < 0;
    return memcmp(a->id, b->id, sizeof a->id) < 0;
}

static bool is_listed(const cal_slice_t *cal, const cal_series_t *x) {
    return cal_series(cal, x->id) == x;
}

static const cal_series_t *next_after(const cal_slice_t *cal, const cal_series_t *after) {
    const cal_series_t *best = NULL;
    size_t i;
    for (i = 0; i < CAL_SERIES_CAP; i++) {
        const cal_series_t *x = &cal->series[i];
        if (!is_listed(cal, x)) continue;
        if (after != NULL && !comes_before(after, x)) continue;
        if (best == NULL || comes_before(x, best)) best = x;
    }
    return best;
}

static size_t count_series(const cal_slice_t *cal) {
    size_t i, n = 0;
    for (i = 0; i < CAL_SERIES_CAP; i++) {
        if (is_listed(cal, &cal->series[i])) n++;
    }
    return n;
}

static bool put_series_line(core_buf_t *text, const caltool_bound_t *b, const cal_series_t *x) {
    if (!caltool_put_plain(text, caltool_field(x->name, sizeof x->name))) return false;
    core_buf_put_str(text, core_str_from_cstr(" | upcoming: "));
    core_buf_put_u64(text, cal_series_upcoming(b->cal, x->id, b->call->now_utc));
    core_buf_put_str(text, core_str_from_cstr(" | id: "));
    caltool_put_id(text, x->id);
    core_buf_put_char(text, '\n');
    return true;
}

static caltool_write_t write_series(core_buf_t *text, const caltool_bound_t *b) {
    const cal_series_t *x = NULL;
    caltool_put_count(text, count_series(b->cal), "series.\n", "series.\n");
    while ((x = next_after(b->cal, x)) != NULL) {
        if (!put_series_line(text, b, x)) return CALTOOL_WRITE_INVALID_UTF8;
    }
    return core_buf_overflow(text) ? CALTOOL_WRITE_OVERFLOW : CALTOOL_WRITE_OK;
}

bool caltool_list_series(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const caltool_bound_t *b = caltool_ready(ctx);
    size_t start;
    if (text == NULL || is_error == NULL) return false;
    *is_error = false;
    if (b == NULL) return caltool_tool_unavailable(text, is_error);
    if (args != NULL && json_type(args) != JSON_OBJECT) {
        return caltool_tool_error(text, is_error, "arguments must be an object");
    }
    if (args != NULL && json_len(args) > 0) return caltool_tool_error(text, is_error, "list_series takes no arguments");
    start = core_buf_len(text);
    return caltool_tool_finish(text, is_error, start, write_series(text, b));
}
