#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

static const char *const k_list[] = {"series_id", "event_id", "date", "offset"};
static const shifttool_names_t k_list_names = {k_list, sizeof k_list / sizeof k_list[0]};

static const char *const k_set[] = {"series_id", "event_id", "date", "shifts"};
static const shifttool_names_t k_set_names = {k_set, sizeof k_set / sizeof k_set[0]};

bool shifttool_read_selector(shifttool_call_t *c, uint8_t series[CLUB_ID_BYTES], bool *chosen) {
    size_t given = 0;
    shifts_event_t ev;
    static const uint8_t zero[CLUB_ID_BYTES] = {0};
    given += shifttool_given(c, "series_id") ? 1u : 0u;
    given += shifttool_given(c, "event_id") ? 1u : 0u;
    given += shifttool_given(c, "date") ? 1u : 0u;
    *chosen = given != 0;
    if (given > 1) return shifttool_fail(c, "give only one of series_id, event_id and date");
    if (given == 0) return true;
    if (shifttool_given(c, "series_id")) return shifttool_read_series(c, series);
    if (!shifttool_read_event(c, &ev)) return false;
    if (memcmp(ev.series, zero, CLUB_ID_BYTES) == 0) return shifttool_fail(c, "the event has no series");
    memcpy(series, ev.series, CLUB_ID_BYTES);
    return true;
}

static bool series_block(shifttool_call_t *c, size_t index) {
    shifttool_put_defaults(c, c->ctx->series[index]);
    return true;
}

static void list_all(shifttool_call_t *c, size_t offset) {
    size_t total = shifts_default_series(c->staff, c->ctx->series, SHIFTS_SERIES_CAP);
    size_t n = total < SHIFTS_SERIES_CAP ? total : SHIFTS_SERIES_CAP, shown;
    core_buf_put_u64(c->text, total);
    shifttool_line(c, " series with default shifts.");
    shown = shifttool_items(c, offset, n, series_block);
    if (offset < n) shifttool_more(c, n - offset - shown, "series", offset + shown);
}

static void list_one(shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]) {
    const shifts_series_t *d = shifts_defaults(c->staff, series);
    if (d == NULL) {
        shifttool_put(c->text, "0 series with default shifts: ");
        shifttool_put_series(c, series);
        shifttool_line(c, " has none.");
        return;
    }
    shifttool_line(c, "1 series with default shifts.");
    shifttool_put_defaults(c, d);
}

bool shifttool_list_default_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    uint8_t series[CLUB_ID_BYTES];
    bool chosen = false;
    size_t offset = 0;
    if (!shifttool_begin(ctx, args, &k_list_names, text, is_error, &c)) return shifttool_done(&c);
    if (!shifttool_read_selector(&c, series, &chosen) || !shifttool_read_offset(&c, &offset)) return shifttool_done(&c);
    if (chosen) {
        list_one(&c, series);
    } else {
        list_all(&c, offset);
    }
    return shifttool_done(&c);
}

static shifttool_outcome_t stage(shifttool_call_t *c, const uint8_t *series, const shifts_line_t *lines, uint8_t n) {
    shifts_stage_t st;
    shifttool_outcome_t outcome = SHIFTTOOL_UNCHANGED;
    uint8_t first, i;
    for (first = 0; first < n && outcome != SHIFTTOOL_REFUSED && outcome != SHIFTTOOL_NOT_RECORDED;
         first = (uint8_t)(first + SHIFTS_STAGE_LINES)) {
        memset(&st, 0, sizeof st);
        memcpy(st.series, series, CLUB_ID_BYTES);
        st.first = first;
        st.total = n;
        st.n = (uint8_t)(n - first < SHIFTS_STAGE_LINES ? n - first : SHIFTS_STAGE_LINES);
        for (i = 0; i < st.n; i++) st.line[i] = lines[first + i];
        outcome = shifttool_submit(c, SHIFTS_STAGE_DEFAULTS, &st, sizeof st);
    }
    return outcome;
}

static shifttool_outcome_t commit(shifttool_call_t *c, const uint8_t *series, uint8_t n) {
    shifts_commit_t cm;
    memset(&cm, 0, sizeof cm);
    memcpy(cm.series, series, CLUB_ID_BYTES);
    cm.since_utc = c->now;
    cm.total = n;
    return shifttool_submit(c, SHIFTS_COMMIT_DEFAULTS, &cm, sizeof cm);
}

static void put_outcome(shifttool_call_t *c, const uint8_t *series, uint8_t n, shifttool_outcome_t outcome) {
    bool changed = outcome == SHIFTTOOL_CHANGED;
    if (n == 0) {
        shifttool_put(c->text, changed ? "Cleared the default shifts of " : "Unchanged: ");
        shifttool_put_series(c, series);
        shifttool_line(c, changed ? "." : " has no default shifts.");
        return;
    }
    shifttool_put(c->text, changed ? "Set the default shifts of " : "Unchanged: the default shifts of ");
    shifttool_put_series(c, series);
    shifttool_line(c, changed ? "." : " are already these.");
}

bool shifttool_set_default_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    uint8_t series[CLUB_ID_BYTES];
    shifts_line_t lines[SHIFTS_LINES_CAP];
    uint8_t n = 0;
    bool chosen = false;
    shifttool_outcome_t outcome;
    if (!shifttool_begin(ctx, args, &k_set_names, text, is_error, &c)) return shifttool_done(&c);
    if (!shifttool_read_selector(&c, series, &chosen)) return shifttool_done(&c);
    if (!chosen) shifttool_fail(&c, "give series_id, event_id or date");
    if (!chosen || !shifttool_read_lines(&c, lines, &n)) return shifttool_done(&c);
    outcome = stage(&c, series, lines, n);
    if (outcome != SHIFTTOOL_REFUSED && outcome != SHIFTTOOL_NOT_RECORDED) outcome = commit(&c, series, n);
    if (outcome == SHIFTTOOL_REFUSED || outcome == SHIFTTOOL_NOT_RECORDED) {
        shifttool_answer_failure(&c, outcome);
        return shifttool_done(&c);
    }
    put_outcome(&c, series, n, outcome);
    if (shifts_defaults(c.staff, series) != NULL) shifttool_put_defaults(&c, shifts_defaults(c.staff, series));
    shifttool_put_followers(&c, series);
    shifttool_put_warning(&c);
    return shifttool_done(&c);
}
