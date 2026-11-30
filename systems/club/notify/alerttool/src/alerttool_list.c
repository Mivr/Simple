#include "systems/club/notify/alerttool/src/alerttool_internal.h"

enum { PERCENT = 100 };

typedef struct {
    notify_filter_t filter;
    uint32_t offset;
    bool from_given;
    bool to_given;
} list_query_t;

typedef struct {
    const char *word;
    uint8_t show;
} status_word_t;

static const char *const list_names[] = {"status", "from_date", "to_date", "offset"};
static const status_word_t status_words[] = {
    {"open", NOTIFY_SHOW_OPEN}, {"done", NOTIFY_SHOW_DONE}, {"all", NOTIFY_SHOW_ALL}};
static const alerttool_noun_t open_noun = {"open notification", "open notifications"};
static const alerttool_noun_t done_noun = {"done notification", "done notifications"};
static const alerttool_noun_t any_noun = {"notification", "notifications"};
static const alerttool_noun_t not_shown_noun = {"more notification not shown", "more notifications not shown"};
static const alerttool_noun_t room_noun = {"more notification", "more notifications"};
static const alerttool_noun_t bytes_noun = {"more byte of notes.", "more bytes of notes."};

static bool status_named(core_str_t word, uint8_t *show) {
    size_t at;
    for (at = 0; at < sizeof status_words / sizeof status_words[0]; at++) {
        if (!core_str_eq(word, core_str_from_cstr(status_words[at].word))) continue;
        *show = status_words[at].show;
        return true;
    }
    return false;
}

static bool status_arg(const json_value_t *args, uint8_t *show, core_buf_t *text) {
    const json_value_t *given = alerttool_arg(args, "status");
    core_str_t word;
    *show = NOTIFY_SHOW_OPEN;
    if (given == NULL) return true;
    if (json_get_str(given, &word) && status_named(word, show)) return true;
    return alerttool_fail(text, "status: give open, done or all.");
}

static bool dates_arg(const json_value_t *args, list_query_t *query, core_buf_t *text) {
    alerttool_arg_t from = alerttool_arg_date(args, "from_date", &query->filter.from_day, text);
    alerttool_arg_t to;
    if (from == ALERTTOOL_ARG_BAD) return false;
    to = alerttool_arg_date(args, "to_date", &query->filter.to_day, text);
    if (to == ALERTTOOL_ARG_BAD) return false;
    query->from_given = from == ALERTTOOL_ARG_GIVEN;
    query->to_given = to == ALERTTOOL_ARG_GIVEN;
    if (query->filter.to_day >= query->filter.from_day) return true;
    return alerttool_fail(text, "to_date: must not be before from_date.");
}

static bool offset_arg(const json_value_t *args, uint32_t *offset, core_buf_t *text) {
    const json_value_t *given = alerttool_arg(args, "offset");
    *offset = 0;
    if (given == NULL || alerttool_whole_number(given, NOTIFY_CAP, offset)) return true;
    alerttool_put(text, "offset: give a whole number from 0 to ");
    alerttool_put_u64(text, NOTIFY_CAP);
    return alerttool_fail(text, ".");
}

static bool list_args(const json_value_t *args, list_query_t *query, core_buf_t *text) {
    query->filter = (notify_filter_t){0, ALERTTOOL_NO_UPPER_DAY, NOTIFY_SHOW_OPEN, {0, 0, 0}};
    query->from_given = false;
    query->to_given = false;
    if (!alerttool_args_object(args, text)) return false;
    if (!alerttool_args_known(args, list_names, sizeof list_names / sizeof list_names[0], text)) return false;
    if (!status_arg(args, &query->filter.show, text)) return false;
    return dates_arg(args, query, text) && offset_arg(args, &query->offset, text);
}

static alerttool_noun_t header_noun(uint8_t show) {
    if (show == NOTIFY_SHOW_OPEN) return open_noun;
    return show == NOTIFY_SHOW_DONE ? done_noun : any_noun;
}

static void put_header(core_buf_t *text, const list_query_t *query, size_t matched) {
    alerttool_put_count(text, matched, header_noun(query->filter.show));
    if (query->from_given) {
        alerttool_put(text, query->to_given ? " raised " : " raised from ");
        alerttool_put_date(text, query->filter.from_day);
    }
    if (query->to_given) {
        alerttool_put(text, query->from_given ? " to " : " raised up to ");
        alerttool_put_date(text, query->filter.to_day);
    }
    alerttool_put_line(text, matched == 0 ? "." : ", newest first.");
}

static bool below_tenth(uint64_t room, uint64_t capacity) {
    return room * PERCENT < capacity * ALERTTOOL_NEARLY_FULL_PERCENT;
}

static void put_warnings(core_buf_t *text, const alerttool_ctx_t *ctx) {
    uint32_t free_slots = notify_free(ctx->alerts), room = notify_note_room(ctx->notes);
    if (free_slots == 0) {
        alerttool_put(text, "Warning: the notification list is full (");
        alerttool_put_u64(text, NOTIFY_CAP);
        alerttool_put_line(text, "); new notifications are not recorded.");
    } else if (below_tenth(free_slots, NOTIFY_CAP)) {
        alerttool_put(text, "Warning: room for ");
        alerttool_put_count(text, free_slots, room_noun);
        alerttool_put_line(text, "; when the list is full, new ones are not recorded.");
    }
    if (!below_tenth(room, NOTIFY_NOTE_POOL)) return;
    alerttool_put(text, "Warning: room for ");
    alerttool_put_count(text, room, bytes_noun);
    core_buf_put_char(text, '\n');
}

static size_t warnings_bytes(core_buf_t *text, const alerttool_ctx_t *ctx) {
    size_t mark = core_buf_len(text), bytes;
    put_warnings(text, ctx);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static bool put_page(core_buf_t *text, const alerttool_ctx_t *ctx, size_t got, size_t limit, size_t *shown) {
    size_t at;
    for (at = 0; at < got; at++) {
        size_t mark = core_buf_len(text);
        alerttool_put_notification(text, ctx, ctx->ids[at]);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            return false;
        }
        (*shown)++;
    }
    return true;
}

static size_t put_lines(core_buf_t *text, alerttool_ctx_t *ctx, const list_query_t *query, size_t limit) {
    size_t shown = 0, matched = 0, got;
    do {
        got = notify_list(ctx->alerts, &query->filter, query->offset + shown, ctx->ids, ALERTTOOL_PAGE_LINES,
                          &matched);
        if (!put_page(text, ctx, got, limit, &shown)) break;
    } while (got > 0);
    return shown;
}

static void put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset) {
    alerttool_put_count(text, not_shown, not_shown_noun);
    alerttool_put(text, "; call again with offset ");
    alerttool_put_u64(text, next_offset);
    alerttool_put_line(text, " to see them.");
}

static void write_list(core_buf_t *text, alerttool_ctx_t *ctx, const list_query_t *query) {
    size_t start = core_buf_len(text), matched = 0, shown = 0, limit;
    notify_list(ctx->alerts, &query->filter, 0, NULL, 0, &matched);
    put_header(text, query, matched);
    limit = start + ALERTTOOL_TEXT_BUDGET - ALERTTOOL_NOT_SHOWN_RESERVE - warnings_bytes(text, ctx);
    if (query->offset < matched) shown = put_lines(text, ctx, query, limit);
    if (query->offset + shown < matched) put_not_shown(text, matched - query->offset - shown, query->offset + shown);
    put_warnings(text, ctx);
}

bool alerttool_list_notifications(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    alerttool_ctx_t *bound = alerttool_bound(ctx);
    list_query_t query;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (!list_args(args, &query, text)) return !core_buf_overflow(text);
    if (bound == NULL) {
        alerttool_put_not_available(text);
        return !core_buf_overflow(text);
    }
    write_list(text, bound, &query);
    *is_error = false;
    return !core_buf_overflow(text);
}
