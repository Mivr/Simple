#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/calendar/caltool/src/caltool_impl.h"

enum {
    LINE_CAP = 264,
    LINE_MAX = EUTIME_DAY_TEXT_BYTES + 1 + 6 + 16 + 1 + CAL_TEXT + 11 + CAL_TEXT + 3 + CALTOOL_UUID_TEXT + 11 + 9 +
               7 + CALTOOL_UUID_TEXT + 1,
    CLOSING_RESERVE = 96
};

_Static_assert(LINE_MAX < LINE_CAP, "one event line fits the line buffer");

typedef struct {
    const cal_slice_t *cal;
    const caltool_find_query_t *q;
} finder_t;

static const char *const status_words[] = {"draft", "published", "completed", "cancelled", "hidden"};

static bool takes_part(const cal_entry_t *e, uint8_t brand) {
    if (brand == 0 || e->core.brand == brand) return true;
    return brand <= CAL_BRANDS_CAP && (e->core.extra_brands & (1u << (brand - 1u))) != 0;
}

static int32_t last_night_of(const cal_entry_t *e, int32_t first) {
    if (e->core.end_utc <= e->core.start_utc) return first;
    return eutime_night(e->core.end_utc - 1, CLUB_UTC_OFFSET_S);
}

static bool matches(const finder_t *f, const cal_entry_t *e) {
    int32_t first;
    if (!e->used || !takes_part(e, f->q->brand)) return false;
    if (f->q->by_series && memcmp(e->series, f->q->series, sizeof e->series) != 0) return false;
    first = cal_event_night(e);
    if (first == INT32_MIN || first > f->q->to_night) return false;
    return last_night_of(e, first) >= f->q->from_night;
}

static bool comes_before(const cal_entry_t *a, const cal_entry_t *b) {
    if (a->core.start_utc != b->core.start_utc) return a->core.start_utc < b->core.start_utc;
    return memcmp(a->core.id, b->core.id, sizeof a->core.id) < 0;
}

static const cal_entry_t *next_after(const finder_t *f, const cal_entry_t *after) {
    const cal_entry_t *best = NULL;
    size_t i;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        const cal_entry_t *e = &f->cal->ev[i];
        if (after != NULL && !comes_before(after, e)) continue;
        if (best != NULL && !comes_before(e, best)) continue;
        if (matches(f, e)) best = e;
    }
    return best;
}

static size_t count_matches(const finder_t *f) {
    size_t i, n = 0;
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        if (matches(f, &f->cal->ev[i])) n++;
    }
    return n;
}

static void put_cstr(core_buf_t *b, const char *text) {
    core_buf_put_str(b, core_str_from_cstr(text));
}

static void put_head(core_buf_t *b, const caltool_find_query_t *q, size_t total) {
    caltool_put_count(b, total, "event", "events");
    put_cstr(b, q->range ? " on the nights " : " on the night of ");
    caltool_put_day(b, q->from_night);
    if (q->range) {
        put_cstr(b, " to ");
        caltool_put_day(b, q->to_night);
    }
    put_cstr(b, " (local time)");
    if (q->offset > 0) {
        put_cstr(b, "; showing from offset ");
        core_buf_put_u64(b, (uint64_t)q->offset);
    }
    put_cstr(b, ".\n");
}

static bool is_zero_id(const uint8_t id[CLUB_ID_BYTES]) {
    static const uint8_t zero[CLUB_ID_BYTES];
    return memcmp(id, zero, CLUB_ID_BYTES) == 0;
}

static bool put_series(core_buf_t *b, const cal_slice_t *cal, const uint8_t series[CLUB_ID_BYTES]) {
    core_str_t name = cal_series_name(cal, series);
    if (is_zero_id(series)) {
        put_cstr(b, "none");
        return true;
    }
    if (name.len == 0) {
        caltool_put_id(b, series);
        return true;
    }
    if (!caltool_put_plain(b, name)) return false;
    put_cstr(b, " (");
    caltool_put_id(b, series);
    put_cstr(b, ")");
    return true;
}

static const char *status_word(uint8_t status) {
    return status < sizeof status_words / sizeof status_words[0] ? status_words[status] : "unknown";
}

static caltool_write_t put_line(core_buf_t *b, const cal_slice_t *cal, const cal_entry_t *e) {
    caltool_put_day(b, cal_event_night(e));
    put_cstr(b, " ");
    caltool_put_span(b, e->core.start_utc, e->core.end_utc);
    put_cstr(b, " ");
    if (!caltool_put_plain(b, caltool_field(e->name, sizeof e->name))) return CALTOOL_WRITE_INVALID_UTF8;
    put_cstr(b, " | series: ");
    if (!put_series(b, cal, e->series)) return CALTOOL_WRITE_INVALID_UTF8;
    put_cstr(b, " | status: ");
    put_cstr(b, status_word(e->core.status));
    put_cstr(b, " | id: ");
    caltool_put_id(b, e->core.id);
    put_cstr(b, "\n");
    return core_buf_overflow(b) ? CALTOOL_WRITE_OVERFLOW : CALTOOL_WRITE_OK;
}

static bool fits_budget(const core_buf_t *text, size_t start, const core_buf_t *line) {
    return core_buf_len(text) - start + core_buf_len(line) + CLOSING_RESERVE <= CALTOOL_TEXT_BUDGET;
}

static caltool_write_t add_line(core_buf_t *text, size_t start, const finder_t *f, const cal_entry_t *e) {
    char storage[LINE_CAP];
    core_buf_t line;
    caltool_write_t rc;
    core_buf_init(&line, storage, sizeof storage);
    rc = put_line(&line, f->cal, e);
    if (rc != CALTOOL_WRITE_OK) return rc;
    if (!fits_budget(text, start, &line)) return CALTOOL_WRITE_OVERFLOW;
    core_buf_put_str(text, core_buf_str(&line));
    return CALTOOL_WRITE_OK;
}

static void put_rest(core_buf_t *text, size_t left, size_t next_offset) {
    caltool_put_count(text, left, "more event", "more events");
    put_cstr(text, " not shown; call find_events again with offset ");
    core_buf_put_u64(text, next_offset);
    put_cstr(text, ".\n");
}

static const cal_entry_t *skip(const finder_t *f, size_t n) {
    const cal_entry_t *e = NULL;
    size_t i;
    for (i = 0; i < n; i++) e = next_after(f, e);
    return e;
}

static caltool_write_t put_events(core_buf_t *text, size_t start, const finder_t *f, size_t total) {
    size_t first = (size_t)f->q->offset;
    size_t shown = 0;
    const cal_entry_t *e = skip(f, first);
    while (shown < CALTOOL_FIND_SHOWN_MAX && (e = next_after(f, e)) != NULL) {
        caltool_write_t rc = add_line(text, start, f, e);
        if (rc == CALTOOL_WRITE_INVALID_UTF8) return rc;
        if (rc == CALTOOL_WRITE_OVERFLOW) break;
        shown++;
    }
    if (first + shown < total) put_rest(text, total - first - shown, first + shown);
    return core_buf_overflow(text) ? CALTOOL_WRITE_OVERFLOW : CALTOOL_WRITE_OK;
}

static caltool_write_t write_found(core_buf_t *text, const finder_t *f) {
    size_t start = core_buf_len(text);
    size_t total = count_matches(f);
    put_head(text, f->q, total);
    if ((uint64_t)f->q->offset >= total) return core_buf_overflow(text) ? CALTOOL_WRITE_OVERFLOW : CALTOOL_WRITE_OK;
    return put_events(text, start, f, total);
}

bool caltool_find_events(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    const caltool_bound_t *b = caltool_ready(ctx);
    caltool_find_query_t q;
    finder_t f;
    size_t start;
    if (text == NULL || is_error == NULL) return false;
    *is_error = false;
    if (b == NULL) return caltool_tool_unavailable(text, is_error);
    if (!caltool_parse_find(b->cal, args, &q, text)) {
        *is_error = true;
        return !core_buf_overflow(text);
    }
    f.cal = b->cal;
    f.q = &q;
    start = core_buf_len(text);
    return caltool_tool_finish(text, is_error, start, write_found(text, &f));
}
