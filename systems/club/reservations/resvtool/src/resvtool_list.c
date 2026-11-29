#include "lib/fmt/eutime/eutime.h"
#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

enum { LIST_ARGS = 4 };

static const char *const k_list_args[LIST_ARGS] = {"event_id", "date", "include_cancelled", "offset"};

static const char k_event_example[] = "6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f";

typedef struct {
    bool with_cancelled;
    uint64_t offset;
    uint64_t position;
    uint64_t resume;
    bool stopped;
} list_walk_t;

typedef struct {
    bool by_event;
    uint8_t event[CLUB_ID_BYTES];
    int32_t night;
    bool with_cancelled;
    resvtool_number_arg_t offset;
} list_args_t;

static bool over_budget(const resvtool_run_t *run) {
    return core_buf_len(run->text) > RESVTOOL_TEXT_BUDGET - RESVTOOL_CLOSING_RESERVE;
}

static void stop_at(list_walk_t *walk, uint64_t position) {
    walk->stopped = true;
    walk->resume = position;
}

static void put_line(const resvtool_run_t *run, const resv_view_t *view) {
    core_buf_t *text = run->text;
    resvtool_put_uuid(text, view->core.id);
    resvtool_put(text, " | ");
    resvtool_put_arrival(text, view->core.arrival_min);
    resvtool_put(text, " | table ");
    resvtool_put_padded(text, view->core.table, RESV_TABLE_BYTES);
    resvtool_put(text, " | party ");
    resvtool_put_number(text, view->core.party);
    resvtool_put(text, " | ");
    resvtool_put_value(text, resv_view_text(run->core, run->texts, view->core.id, RESV_TEXT_NAME));
    resvtool_put(text, " | ");
    resvtool_put(text, resvtool_status_word(view->core.status));
    resvtool_put(text, " | ");
    resvtool_put(text, resvtool_mark_word(view->mark));
    resvtool_put(text, "\n");
}

static bool header_fits(const resvtool_run_t *run, const uint8_t event[CLUB_ID_BYTES], size_t total) {
    size_t before = core_buf_len(run->text);
    resvtool_put_count(run->text, total, "reservation", "reservations");
    resvtool_put(run->text, " for event ");
    resvtool_put_event(run, event);
    resvtool_put(run->text, ".\n");
    if (!over_budget(run)) return true;
    core_buf_truncate(run->text, before);
    return false;
}

static void put_lines(const resvtool_run_t *run, list_walk_t *walk, const uint8_t event[CLUB_ID_BYTES], size_t first) {
    resv_view_t *views = run->ctx->views;
    size_t want = first + RESVTOOL_LIST_CAP < RESVTOOL_VIEWS_CAP ? first + RESVTOOL_LIST_CAP : RESVTOOL_VIEWS_CAP;
    size_t total = resv_list_event(run->core, event, walk->with_cancelled, views, want), at;
    size_t last = total < want ? total : want;
    for (at = first; at < last; at++) {
        size_t before = core_buf_len(run->text);
        put_line(run, &views[at]);
        if (!over_budget(run)) continue;
        core_buf_truncate(run->text, before);
        stop_at(walk, walk->position + at);
        return;
    }
    if (last < total) stop_at(walk, walk->position + last);
}

static void walk_event(const resvtool_run_t *run, list_walk_t *walk, const uint8_t event[CLUB_ID_BYTES]) {
    size_t total = resv_list_event(run->core, event, walk->with_cancelled, NULL, 0);
    uint64_t end = walk->position + total;
    size_t first = walk->offset > walk->position ? (size_t)(walk->offset - walk->position) : 0;
    if (walk->stopped) return;
    if (end <= walk->offset && (total > 0 || walk->position < walk->offset)) {
        walk->position = end;
        return;
    }
    if (!header_fits(run, event, total)) {
        stop_at(walk, walk->position + first);
        return;
    }
    put_lines(run, walk, event, first);
    if (!walk->stopped) walk->position = end;
}

static void put_closing(const resvtool_run_t *run, const list_walk_t *walk, uint64_t total) {
    if (!walk->stopped) return;
    resvtool_put_count(run->text, total - walk->resume, "more reservation", "more reservations");
    resvtool_put(run->text, " not shown; call list_reservations with offset ");
    resvtool_put_number(run->text, walk->resume);
    resvtool_put(run->text, " and the same other arguments to see them.\n");
}

static bool offset_fits(const resvtool_run_t *run, const list_args_t *got, uint64_t total) {
    uint64_t highest = total > 0 ? total - 1 : 0;
    if ((uint64_t)got->offset.value <= highest) return true;
    resvtool_put(run->text, "offset: expected an integer from 0 to ");
    resvtool_put_number(run->text, highest);
    resvtool_fail(run, "");
    return false;
}

static void list_event(const resvtool_run_t *run, const list_args_t *got) {
    list_walk_t walk = {got->with_cancelled, (uint64_t)got->offset.value, 0, 0, false};
    size_t total = resv_list_event(run->core, got->event, got->with_cancelled, NULL, 0);
    if (!offset_fits(run, got, total)) return;
    walk_event(run, &walk, got->event);
    put_closing(run, &walk, total);
}

static size_t known_events(const resvtool_run_t *run, int32_t night) {
    const cal_entry_t **events = run->ctx->events;
    int64_t from_utc = eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(night + 1, CLUB_UTC_OFFSET_S);
    size_t found = cal_events_between(run->calendar, from_utc, to_utc, events, RESVTOOL_EVENTS_CAP), at, kept = 0;
    for (at = 0; at < found && at < RESVTOOL_EVENTS_CAP; at++) {
        if (resvtool_known_event(events[at])) events[kept++] = events[at];
    }
    return kept;
}

static uint64_t night_total(const resvtool_run_t *run, size_t n_events, bool with_cancelled) {
    uint64_t total = 0;
    size_t at;
    for (at = 0; at < n_events; at++) {
        total += resv_list_event(run->core, run->ctx->events[at]->core.id, with_cancelled, NULL, 0);
    }
    return total;
}

static void list_night(const resvtool_run_t *run, const list_args_t *got) {
    list_walk_t walk = {got->with_cancelled, (uint64_t)got->offset.value, 0, 0, false};
    size_t n_events = known_events(run, got->night), at;
    uint64_t total = night_total(run, n_events, got->with_cancelled);
    if (!offset_fits(run, got, total)) return;
    if (n_events == 0) {
        resvtool_put(run->text, "No events on ");
        resvtool_put_day(run->text, got->night);
        resvtool_put(run->text, ".\n");
        return;
    }
    resvtool_put_count(run->text, total, "reservation", "reservations");
    resvtool_put(run->text, " on ");
    resvtool_put_day(run->text, got->night);
    resvtool_put(run->text, " in ");
    resvtool_put_count(run->text, n_events, "event", "events");
    resvtool_put(run->text, ".\n");
    for (at = 0; at < n_events; at++) walk_event(run, &walk, run->ctx->events[at]->core.id);
    put_closing(run, &walk, total);
}

static bool list_target(const resvtool_run_t *run, const json_value_t *args, list_args_t *got) {
    bool by_id = resvtool_given(args, "event_id"), by_date = resvtool_given(args, "date");
    if (by_id && !resvtool_arg_uuid(run, args, "event_id", k_event_example, got->event)) return false;
    if (by_date && !resvtool_arg_date(run, args, &got->night)) return false;
    if (by_id && by_date) {
        resvtool_fail(run, "give event_id or date, not both");
        return false;
    }
    if (!by_id && !by_date) {
        resvtool_fail(run, "give event_id or date");
        return false;
    }
    got->by_event = by_id;
    return true;
}

bool resvtool_list_reservations(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    resvtool_run_t run;
    list_args_t got = {false, {0}, 0, false, {false, 0}};
    if (!resvtool_start(ctx, text, is_error, &run)) return resvtool_finish(&run);
    if (!resvtool_args_known(&run, args, k_list_args, LIST_ARGS) || !list_target(&run, args, &got) ||
        !resvtool_arg_bool(&run, args, "include_cancelled", &got.with_cancelled) ||
        !resvtool_arg_offset(&run, args, &got.offset)) {
        return resvtool_finish(&run);
    }
    if (got.by_event) {
        list_event(&run, &got);
    } else {
        list_night(&run, &got);
    }
    return resvtool_finish(&run);
}
