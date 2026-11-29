#include "systems/club/calendar/caltool/src/caltool_impl.h"

enum { URL_SIZE = sizeof(((cal_brand_t *)0)->url_base) + CAL_TEXT + 1 };

static const char *kind_name(uint8_t kind) {
    if (kind == 1) return "party";
    if (kind == 2) return "social";
    if (kind == 3) return "education";
    return "none";
}

static void member_string(json_writer_t *w, const char *key, core_str_t value) {
    json_w_key(w, core_str_from_cstr(key));
    json_w_string(w, value);
}

static void member_time(json_writer_t *w, const char *key, int64_t unix_seconds) {
    char iso[CALTOOL_ISO_SIZE];
    caltool_iso_utc(unix_seconds, iso);
    member_string(w, key, core_str_from_cstr(iso));
}

static const cal_brand_t *brand_of(const cal_slice_t *cal, uint8_t brand) {
    if (brand < 1 || brand > CAL_BRANDS_CAP) return NULL;
    if (cal->brand[brand - 1].brand != brand) return NULL;
    return &cal->brand[brand - 1];
}

static void member_url(json_writer_t *w, const cal_brand_t *brand, const cal_entry_t *e) {
    char storage[URL_SIZE];
    core_buf_t url;
    core_str_t base = brand == NULL ? (core_str_t){NULL, 0} : caltool_field(brand->url_base, sizeof brand->url_base);
    core_str_t slug = caltool_field(e->slug, sizeof e->slug);
    if (base.len == 0 || slug.len == 0) return;
    core_buf_init(&url, storage, sizeof storage);
    core_buf_put_str(&url, base);
    core_buf_put_str(&url, slug);
    member_string(w, "url", core_buf_str(&url));
}

static void write_event(json_writer_t *w, const cal_slice_t *cal, const cal_entry_t *e) {
    const cal_brand_t *brand = brand_of(cal, e->core.brand);
    core_str_t brand_name = brand == NULL ? (core_str_t){NULL, 0} : caltool_field(brand->name, sizeof brand->name);
    json_w_begin_object(w);
    member_string(w, "name", caltool_field(e->name, sizeof e->name));
    member_time(w, "start_utc", e->core.start_utc);
    member_time(w, "end_utc", e->core.end_utc);
    member_string(w, "brand", brand_name);
    member_string(w, "kind", core_str_from_cstr(kind_name(e->core.kind)));
    json_w_key(w, core_str_from_cstr("sold_out"));
    json_w_bool(w, (e->core.flags & 1u) != 0);
    member_url(w, brand, e);
    json_w_end_object(w);
}

static void write_events(json_writer_t *w, const cal_slice_t *cal, const cal_entry_t *const *events, size_t count) {
    size_t i;
    json_w_begin_array(w);
    for (i = 0; i < count; i++) write_event(w, cal, events[i]);
    json_w_end_array(w);
}

caltool_write_t caltool_write_result(core_buf_t *text, const cal_slice_t *cal, int64_t now_utc, const cal_entry_t *const *events,
                          size_t count) {
    json_writer_t w;
    size_t start = core_buf_len(text);
    json_w_init(&w, text);
    json_w_begin_object(&w);
    member_time(&w, "now_utc", now_utc);
    json_w_key(&w, core_str_from_cstr("count"));
    json_w_u64(&w, count);
    json_w_key(&w, core_str_from_cstr("events"));
    write_events(&w, cal, events, count);
    json_w_end_object(&w);
    if (core_buf_overflow(text)) return CALTOOL_WRITE_OVERFLOW;
    if (!json_w_done(&w)) {
        core_buf_truncate(text, start);
        return CALTOOL_WRITE_INVALID_UTF8;
    }
    return CALTOOL_WRITE_OK;
}
