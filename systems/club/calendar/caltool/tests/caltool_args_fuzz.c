#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/club/calendar/caltool/caltool.h"

enum {
    ARENA_BYTES = 1 << 20,
    TEXT_BYTES = 65536,
    BUILT_BYTES = 4096,
    TEXT_BUDGET = 24000,
    NIGHT_START = 1796378400,
    PREPARED_EVENTS = 40
};

static const char *const keys[] = {"date", "from_date", "to_date", "brand", "series_id", "offset", "limit", "x"};
static const char *const values[] = {
    "\"2026-12-04\"", "\"2026-12-05\"", "\"2027-01-31\"", "\"2026-11-01\"", "\"2026-13-01\"", "7", "-1", "100",
    "null", "\"Party Hall\"", "\"twin\"", "\"Monthly Example\"", "\"5e000000-0000-0000-0000-000000000001\"",
    "\"\"", "[1]", "{}", "1.5", "true", "\"x\"", "0", "9223372036854775807"};

static cal_slice_t g_slice;
static club_call_t g_call = {1, NIGHT_START};
static caltool_bound_t g_bound;
static char g_arena_mem[ARENA_BYTES];
static char g_text[TEXT_BYTES];
static char g_built[BUILT_BYTES];
static bool g_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static const ev_type_t *row_of(uint16_t id) {
    size_t i;
    for (i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == id) return &cal_types[i];
    }
    return NULL;
}

static void fold(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    memset(&e, 0, sizeof e);
    require(ev_put(&e, row_of(type), payload, n));
    cal_fold(&g_slice, &e);
}

static const void *slice_of(void *ctx, uint8_t slice) {
    (void)ctx;
    return slice == CLUB_SLICE_CALENDAR ? &g_slice : NULL;
}

static void prepare_brands_and_series(void) {
    static const char *const names[] = {"Monthly Example", "Twin", "twin", "Bad \xC3"};
    cal_brand_t b;
    cal_series_t s;
    uint8_t i;
    memset(&b, 0, sizeof b);
    b.brand = 1;
    memcpy(b.name, "Party Hall", 10);
    fold(CAL_BRAND_SET, &b, sizeof b);
    for (i = 0; i < 4; i++) {
        memset(&s, 0, sizeof s);
        s.id[0] = 0x5E;
        s.id[15] = (uint8_t)(i + 1);
        memcpy(s.name, names[i], strlen(names[i]));
        fold(CAL_SERIES_SET, &s, sizeof s);
    }
}

static void prepare_event(uint8_t n) {
    cal_event_core_t c;
    cal_event_text_t t;
    cal_event_series_t s;
    memset(&c, 0, sizeof c);
    c.id[0] = 0xE1;
    c.id[15] = n;
    c.start_utc = NIGHT_START + (int64_t)n * 21600;
    c.end_utc = c.start_utc + (int64_t)(n % 5) * 18000;
    c.brand = 1;
    c.status = (uint8_t)(n % 5);
    fold(CAL_EVENT_SET, &c, sizeof c);
    memset(&t, 0, sizeof t);
    memcpy(t.id, c.id, sizeof t.id);
    memcpy(t.text, n == 33 ? "Bad \xFF" : "Night\tExample", n == 33 ? 5 : 13);
    fold(CAL_EVENT_NAMED, &t, sizeof t);
    memcpy(s.id, c.id, sizeof s.id);
    memset(s.series, 0, sizeof s.series);
    s.series[0] = 0x5E;
    s.series[15] = (uint8_t)(n % 6);
    fold(CAL_EVENT_SERIES_SET, &s, sizeof s);
}

static void prepare(void) {
    club_env_t env = {{NULL, slice_of}, {NULL, NULL}, &g_call};
    uint8_t i;
    memset(&g_slice, 0, sizeof g_slice);
    prepare_brands_and_series();
    for (i = 1; i <= PREPARED_EVENTS; i++) prepare_event(i);
    require(caltool_toolset.bind(&g_bound, &env));
    g_ready = true;
}

static bool valid_utf8(core_str_t s) {
    size_t at = 0;
    while (at < s.len) {
        size_t n = json_utf8_seq_len((const unsigned char *)s.ptr + at, s.len - at);
        if (n == 0) return false;
        at += n;
    }
    return true;
}

static void call_all(const json_value_t *args) {
    size_t tool;
    for (tool = 0; tool < caltool_toolset.n_tools; tool++) {
        core_buf_t text;
        bool is_error = false;
        require(core_buf_init(&text, g_text, sizeof g_text));
        require(caltool_toolset.tools[tool].call(&g_bound, args, &text, &is_error));
        require(valid_utf8(core_buf_str(&text)));
        require(tool == 0 || core_buf_len(&text) <= TEXT_BUDGET);
        require(core_buf_init(&text, g_text, 48));
        (void)caltool_toolset.tools[tool].call(&g_bound, args, &text, &is_error);
    }
}

static void parse_and_call(core_str_t in) {
    core_arena_t arena;
    const json_value_t *args = NULL;
    core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem);
    if (json_parse(&arena, in, NULL, &args, NULL) != JSON_OK) args = NULL;
    call_all(args);
}

static core_str_t build_object(const uint8_t *data, size_t size) {
    core_buf_t b;
    size_t i;
    require(core_buf_init(&b, g_built, sizeof g_built));
    core_buf_put_char(&b, '{');
    for (i = 0; i + 1 < size && i < 24; i += 2) {
        if (i > 0) core_buf_put_char(&b, ',');
        core_buf_put_char(&b, '"');
        core_buf_put_str(&b, core_str_from_cstr(keys[data[i] % (sizeof keys / sizeof keys[0])]));
        core_buf_put_str(&b, core_str_from_cstr("\":"));
        core_buf_put_str(&b, core_str_from_cstr(values[data[i + 1] % (sizeof values / sizeof values[0])]));
    }
    core_buf_put_char(&b, '}');
    return core_buf_str(&b);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!g_ready) prepare();
    g_call.now_utc = NIGHT_START + (size > 0 ? (int64_t)data[0] * 3600 : 0);
    parse_and_call((core_str_t){(const char *)data, size});
    parse_and_call(build_object(data, size));
    return 0;
}
