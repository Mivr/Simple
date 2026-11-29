#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/shifttool/src/shifttool_impl.h"

typedef struct {
    bool by_event;
    bool by_date;
    bool by_range;
    int32_t from;
    int32_t to;
    uint32_t person;
    size_t offset;
} list_args_t;

static const char *const k_names[] = {"event_id", "date", "from_date", "to_date", "person", "offset"};
static const shifttool_names_t k_list_names = {k_names, sizeof k_names / sizeof k_names[0]};

static const char k_forbidden[] =
    "use event_id, date, or from_date and to_date, each alone or (date or from_date and to_date) with person";

static bool read_forms(const shifttool_call_t *c, list_args_t *a, int32_t *date) {
    memset(a, 0, sizeof *a);
    if (!shifttool_read_date(c, "date", date)) return false;
    if (!shifttool_read_date(c, "from_date", &a->from)) return false;
    if (!shifttool_read_date(c, "to_date", &a->to)) return false;
    if (!shifttool_read_person(c, false, &a->person)) return false;
    return shifttool_read_offset(c, &a->offset);
}

static bool read_combination(const shifttool_call_t *c, list_args_t *a, int32_t date) {
    bool from = shifttool_given(c, "from_date"), to = shifttool_given(c, "to_date");
    a->by_event = shifttool_given(c, "event_id");
    a->by_date = shifttool_given(c, "date");
    a->by_range = from && to;
    if (from != to) return shifttool_fail(c, "from_date and to_date must be given together");
    if (a->by_event && (a->by_date || a->by_range || a->person != 0)) return shifttool_fail(c, k_forbidden);
    if (a->by_date && a->by_range) return shifttool_fail(c, k_forbidden);
    if (a->by_date) a->from = a->to = date;
    if (a->to < a->from) return shifttool_fail(c, "to_date must not be before from_date");
    if (a->to - a->from >= SHIFTTOOL_RANGE_NIGHTS) return shifttool_fail(c, "a range holds at most 31 nights");
    return true;
}

_Static_assert(SHIFTTOOL_RANGE_NIGHTS == 31, "the list_shifts texts say 31 nights");

static bool event_block(shifttool_call_t *c, size_t index) {
    shifttool_put_block(c, &c->ctx->events[index]);
    return true;
}

static void put_totals(shifttool_call_t *c, size_t n) {
    size_t shifts = 0, open = 0, i, j;
    for (i = 0; i < n; i++) {
        size_t m = shifttool_view(c, &c->ctx->events[i]);
        shifts += m;
        for (j = 0; j < m; j++) open += c->ctx->view[j].person == 0 ? 1u : 0u;
    }
    shifttool_put(c->text, ", ");
    shifttool_put_count(c->text, shifts, "shift", "shifts");
    shifttool_put(c->text, ", ");
    core_buf_put_u64(c->text, open);
    shifttool_line(c, " open.");
}

static void put_blocks(shifttool_call_t *c, size_t n, size_t total, size_t offset) {
    size_t shown = shifttool_items(c, offset, n, event_block);
    if (offset < total) shifttool_more(c, total - offset - shown, "events", offset + shown);
    shifttool_put_warning(c);
}

static void list_range(shifttool_call_t *c, const list_args_t *a) {
    int64_t from = eutime_night_start_utc(a->from, CLUB_UTC_OFFSET_S);
    int64_t to = eutime_night_start_utc(a->to + 1, CLUB_UTC_OFFSET_S);
    size_t total = shifts_events_between(c->staff, c->cal, from, to, c->ctx->events, SHIFTTOOL_EVENTS_CAP);
    size_t n = total < SHIFTTOOL_EVENTS_CAP ? total : SHIFTTOOL_EVENTS_CAP;
    shifttool_put_count(c->text, total, "event", "events");
    shifttool_put(c->text, a->by_date ? " on " : " from ");
    shifttool_put_day(c->text, a->from);
    if (!a->by_date) {
        shifttool_put(c->text, " to ");
        shifttool_put_day(c->text, a->to);
    }
    put_totals(c, n);
    put_blocks(c, n, total, a->offset);
}

static void list_one(shifttool_call_t *c, const list_args_t *a) {
    shifttool_put(c->text, "1 event");
    put_totals(c, 1);
    put_blocks(c, 1, 1, a->offset);
}

static void default_week(const shifttool_call_t *c, list_args_t *a) {
    if (a->by_date || a->by_range || a->by_event) return;
    a->from = eutime_night(c->now, CLUB_UTC_OFFSET_S);
    a->to = a->from + SHIFTTOOL_DEFAULT_NIGHTS - 1;
}

bool shifttool_list_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    shifttool_call_t c;
    list_args_t a;
    int32_t date = 0;
    if (!shifttool_begin(ctx, args, &k_list_names, text, is_error, &c)) return shifttool_done(&c);
    if (!read_forms(&c, &a, &date) || !read_combination(&c, &a, date)) return shifttool_done(&c);
    if (a.by_event && !shifttool_read_event_id(&c, &c.ctx->events[0])) return shifttool_done(&c);
    if (a.person != 0) {
        shifttool_span_t span = {!a.by_date && !a.by_range, a.by_date, a.from, a.to, "of", a.offset};
        shifttool_list_person(&c, a.person, &span);
        return shifttool_done(&c);
    }
    default_week(&c, &a);
    if (a.by_event) {
        list_one(&c, &a);
    } else {
        list_range(&c, &a);
    }
    return shifttool_done(&c);
}
