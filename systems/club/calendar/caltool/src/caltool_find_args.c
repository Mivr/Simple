#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/calendar/caltool/src/caltool_impl.h"

static const char *const find_keys[] = {"date", "from_date", "to_date", "brand", "series_id", "offset"};

typedef struct {
    const json_value_t *date;
    const json_value_t *from;
    const json_value_t *to;
} nights_args_t;

static bool fail(core_buf_t *message, const char *text) {
    core_buf_put_str(message, core_str_from_cstr(text));
    return false;
}

static const json_value_t *member(const json_value_t *args, const char *key) {
    return json_obj_get(args, core_str_from_cstr(key));
}

static bool is_find_key(core_str_t key) {
    size_t i;
    for (i = 0; i < sizeof find_keys / sizeof find_keys[0]; i++) {
        if (core_str_eq(key, core_str_from_cstr(find_keys[i]))) return true;
    }
    return false;
}

static bool all_find_keys(const json_value_t *args) {
    size_t i;
    for (i = 0; i < json_len(args); i++) {
        if (!is_find_key(json_key_at(args, i))) return false;
    }
    return true;
}

static bool day_of(const json_value_t *v, int32_t *day) {
    core_str_t text;
    return json_get_str(v, &text) && eutime_day_from_text(text, day);
}

static bool range_too_long(core_buf_t *message) {
    core_buf_put_str(message, core_str_from_cstr("the range is at most "));
    core_buf_put_u64(message, CALTOOL_FIND_NIGHTS_MAX);
    core_buf_put_str(message, core_str_from_cstr(" nights"));
    return false;
}

static bool parse_range(const nights_args_t *a, caltool_find_query_t *q, core_buf_t *message) {
    q->range = true;
    if (!day_of(a->from, &q->from_night)) return fail(message, "from_date must be a date as YYYY-MM-DD");
    if (!day_of(a->to, &q->to_night)) return fail(message, "to_date must be a date as YYYY-MM-DD");
    if (q->to_night < q->from_night) return fail(message, "to_date must not be before from_date");
    if (q->to_night - q->from_night + 1 > CALTOOL_FIND_NIGHTS_MAX) return range_too_long(message);
    return true;
}

static bool parse_nights(const json_value_t *args, caltool_find_query_t *q, core_buf_t *message) {
    nights_args_t a = {member(args, "date"), member(args, "from_date"), member(args, "to_date")};
    if (a.date != NULL && (a.from != NULL || a.to != NULL)) {
        return fail(message, "give either date or from_date and to_date, not both");
    }
    if (a.date == NULL && a.from == NULL && a.to == NULL) return fail(message, "give date, or from_date and to_date");
    if (a.date == NULL && (a.from == NULL || a.to == NULL)) return fail(message, "from_date and to_date go together");
    if (a.date == NULL) return parse_range(&a, q, message);
    q->range = false;
    if (!day_of(a.date, &q->from_night)) return fail(message, "date must be a date as YYYY-MM-DD");
    q->to_night = q->from_night;
    return true;
}

static bool parse_brand(const cal_slice_t *cal, const json_value_t *args, caltool_find_query_t *q,
                        core_buf_t *message) {
    const json_value_t *v = member(args, "brand");
    core_str_t name;
    if (v == NULL) return true;
    if (!json_get_str(v, &name)) return fail(message, "brand must be a string");
    q->brand = caltool_brand_by_name(cal, name);
    if (q->brand == 0) return fail(message, "unknown brand");
    return true;
}

static size_t series_by_name(const cal_slice_t *cal, core_str_t name, uint8_t found[CLUB_ID_BYTES]) {
    size_t i, n = 0;
    if (name.len == 0) return 0;
    for (i = 0; i < CAL_SERIES_CAP; i++) {
        const cal_series_t *x = &cal->series[i];
        if (cal_series(cal, x->id) != x) continue;
        if (!caltool_lower_equal(caltool_field(x->name, sizeof x->name), name)) continue;
        memcpy(found, x->id, CLUB_ID_BYTES);
        n++;
    }
    return n;
}

static bool parse_series(const cal_slice_t *cal, const json_value_t *args, caltool_find_query_t *q,
                         core_buf_t *message) {
    const json_value_t *v = member(args, "series_id");
    core_str_t text;
    size_t n;
    if (v == NULL) return true;
    if (!json_get_str(v, &text)) return fail(message, "series_id must be a string");
    q->by_series = true;
    if (club_id_from_uuid_text(q->series, text.ptr, text.len)) return true;
    n = series_by_name(cal, text, q->series);
    if (n == 0) return fail(message, "unknown series");
    if (n > 1) return fail(message, "more than one series has that name; give its id");
    return true;
}

static bool parse_offset(const json_value_t *args, caltool_find_query_t *q, core_buf_t *message) {
    const json_value_t *v = member(args, "offset");
    if (v == NULL) return true;
    if (!json_get_i64(v, &q->offset) || q->offset < 0) return fail(message, "offset must be an integer, 0 or more");
    return true;
}

bool caltool_parse_find(const cal_slice_t *cal, const json_value_t *args, caltool_find_query_t *query,
                        core_buf_t *message) {
    memset(query, 0, sizeof *query);
    if (args == NULL) return fail(message, "give date, or from_date and to_date");
    if (json_type(args) != JSON_OBJECT) return fail(message, "arguments must be an object");
    if (!all_find_keys(args)) {
        return fail(message,
                    "unknown argument; the arguments are date, from_date, to_date, brand, series_id and offset");
    }
    return parse_nights(args, query, message) && parse_brand(cal, args, query, message) &&
           parse_series(cal, args, query, message) && parse_offset(args, query, message);
}
