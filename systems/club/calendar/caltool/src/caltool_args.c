#include <string.h>

#include "systems/club/calendar/caltool/src/caltool_impl.h"

static const char key_limit[] = "limit";
static const char key_brand[] = "brand";

static core_str_t literal(const char *text) {
    return core_str_from_cstr(text);
}

bool caltool_lower_equal(core_str_t a, core_str_t b) {
    size_t i;
    if (a.len != b.len) return false;
    for (i = 0; i < a.len; i++) {
        char x = a.ptr[i];
        char y = b.ptr[i];
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return false;
    }
    return true;
}

core_str_t caltool_field(const char *bytes, size_t cap) {
    const char *end = memchr(bytes, 0, cap);
    core_str_t s = {bytes, end == NULL ? cap : (size_t)(end - bytes)};
    return s;
}

static bool fail(core_buf_t *message, const char *text) {
    core_buf_put_str(message, literal(text));
    return false;
}

static bool all_names_known(const json_value_t *args) {
    size_t i;
    for (i = 0; i < json_len(args); i++) {
        core_str_t k = json_key_at(args, i);
        if (!core_str_eq(k, literal(key_limit)) && !core_str_eq(k, literal(key_brand))) return false;
    }
    return true;
}

static bool parse_limit(const json_value_t *args, caltool_query_t *query, core_buf_t *message) {
    const json_value_t *v = json_obj_get(args, literal(key_limit));
    int64_t n;
    if (v == NULL) return true;
    if (!json_get_i64(v, &n) || n < CALTOOL_LIMIT_MIN || n > CALTOOL_LIMIT_MAX) {
        return fail(message, "limit must be an integer from 1 to 50");
    }
    query->limit = n;
    return true;
}

uint8_t caltool_brand_by_name(const cal_slice_t *cal, core_str_t name) {
    size_t i;
    for (i = 0; i < CAL_BRANDS_CAP; i++) {
        const cal_brand_t *b = &cal->brand[i];
        if (b->brand == 0) continue;
        if (caltool_lower_equal(caltool_field(b->name, sizeof b->name), name)) return b->brand;
    }
    return 0;
}

static bool parse_brand(const cal_slice_t *cal, const json_value_t *args, caltool_query_t *query,
                        core_buf_t *message) {
    const json_value_t *v = json_obj_get(args, literal(key_brand));
    core_str_t name;
    if (v == NULL) return true;
    if (!json_get_str(v, &name)) return fail(message, "brand must be a string");
    query->brand = caltool_brand_by_name(cal, name);
    if (query->brand == 0) return fail(message, "unknown brand");
    return true;
}

bool caltool_parse_query(const cal_slice_t *cal, const json_value_t *args, caltool_query_t *query,
                         core_buf_t *message) {
    query->limit = CALTOOL_LIMIT_DEFAULT;
    query->brand = 0;
    if (args == NULL) return true;
    if (json_type(args) != JSON_OBJECT) return fail(message, "arguments must be an object");
    if (!all_names_known(args)) return fail(message, "unknown argument; the arguments are limit and brand");
    return parse_limit(args, query, message) && parse_brand(cal, args, query, message);
}
