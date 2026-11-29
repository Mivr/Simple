#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/calendar/caltool/caltool.h"

void ctfx_reset(void);
void ctfx_set_brand(uint8_t brand, const char *name, const char *url_base);
cal_event_core_t ctfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
void ctfx_put(const cal_event_core_t *c, const char *name, size_t name_len, const char *slug);
void ctfx_add(unsigned n, int64_t start, int64_t end, uint8_t brand, const char *name, const char *slug);
void ctfx_set_now(int64_t now_utc);
bool ctfx_call(const char *args_json, size_t text_cap, bool *is_error);
bool ctfx_call_ctx(void *ctx, bool *is_error);
const char *ctfx_text(void);
const json_value_t *ctfx_result(void);
const json_value_t *ctfx_member(const json_value_t *obj, const char *key);
bool ctfx_member_is(const json_value_t *obj, const char *key, const char *expected);
bool ctfx_member_is_bytes(const json_value_t *obj, const char *key, const char *expected, size_t n);
int64_t ctfx_member_int(const json_value_t *obj, const char *key);
bool ctfx_member_bool(const json_value_t *obj, const char *key);
const cal_slice_t *ctfx_slice(void);

typedef struct {
    const char *name, *start, *end, *brand, *kind, *url;
    bool sold_out;
} expected_t;

static const char url_base[] = "https://events.example/e/";

static void setup(void) {
    ctfx_reset();
    ctfx_set_brand(1, "Party Hall", url_base);
    ctfx_set_brand(2, "Quiet Room", "");
}

static void add_many(unsigned count) {
    unsigned i;
    for (i = 0; i < count; i++) ctfx_add(i + 1, 1000 + (int64_t)i, 5000, 1, "Filler night", "filler");
}

static const json_value_t *events_of(const json_value_t *root) {
    return ctfx_member(root, "events");
}

static void expect_event(ctest_t *t, const json_value_t *root, size_t i, const expected_t *x) {
    const json_value_t *e = json_at(events_of(root), i);
    CHECK(t, ctfx_member_is(e, "name", x->name));
    CHECK(t, ctfx_member_is(e, "start_utc", x->start));
    CHECK(t, ctfx_member_is(e, "end_utc", x->end));
    CHECK(t, ctfx_member_is(e, "brand", x->brand));
    CHECK(t, ctfx_member_is(e, "kind", x->kind));
    CHECK(t, ctfx_member_bool(e, "sold_out") == x->sold_out);
    CHECK(t, json_type(ctfx_member(e, "sold_out")) == JSON_BOOL);
    if (x->url != NULL) CHECK(t, ctfx_member_is(e, "url", x->url));
    else CHECK(t, ctfx_member(e, "url") == NULL);
}

static const json_value_t *call_ok(ctest_t *t, const char *args) {
    bool is_error = true;
    const json_value_t *root;
    CHECK(t, ctfx_call(args, 16384, &is_error));
    CHECK(t, !is_error);
    root = ctfx_result();
    CHECK(t, json_type(root) == JSON_OBJECT);
    CHECK(t, json_len(root) == 3);
    CHECK(t, json_type(events_of(root)) == JSON_ARRAY);
    CHECK(t, ctfx_member_int(root, "count") == (int64_t)json_len(events_of(root)));
    return root;
}

static void t_empty_calendar_gives_zero_events(ctest_t *t) {
    const json_value_t *root;
    ctfx_reset();
    ctfx_set_now(1796500800);
    root = call_ok(t, NULL);
    CHECK_EQ_I64(t, ctfx_member_int(root, "count"), 0);
    CHECK_EQ_U64(t, json_len(events_of(root)), 0);
    CHECK(t, ctfx_member_is(root, "now_utc", "2026-12-05T20:00:00Z"));
    CHECK_EQ_STR(t, ctfx_text(), "{\"now_utc\":\"2026-12-05T20:00:00Z\",\"count\":0,\"events\":[]}");
}

static void t_default_limit_is_twenty(ctest_t *t) {
    setup();
    add_many(25);
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, NULL), "count"), 20);
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, "{}"), "count"), 20);
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, "{\"brand\":\"party hall\"}"), "count"), 20);
}

static void t_limit_one_returns_the_first_event(ctest_t *t) {
    const json_value_t *root;
    setup();
    ctfx_add(1, 2000, 3000, 1, "Later", "");
    ctfx_add(2, 1000, 3000, 1, "Earlier", "");
    root = call_ok(t, "{\"limit\":1}");
    CHECK_EQ_I64(t, ctfx_member_int(root, "count"), 1);
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "name", "Earlier"));
}

static void t_limit_fifty_returns_fifty(ctest_t *t) {
    setup();
    add_many(60);
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, "{\"limit\":50}"), "count"), 50);
}

static void t_fewer_events_than_the_limit(ctest_t *t) {
    setup();
    add_many(3);
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, "{\"limit\":50}"), "count"), 3);
}

static void t_events_come_in_cal_upcoming_order(ctest_t *t) {
    const cal_entry_t *want[8];
    const json_value_t *root;
    size_t n, i;
    setup();
    ctfx_add(0x0203, 100, 900, 1, "C", "");
    ctfx_add(0x0105, 100, 900, 1, "B", "");
    ctfx_add(0x0104, 100, 900, 1, "A", "");
    ctfx_add(7, 50, 900, 2, "First", "");
    ctfx_add(8, 400, 900, 2, "Last", "");
    n = cal_upcoming(ctfx_slice(), 0, 0, want, 8);
    root = call_ok(t, NULL);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, json_len(events_of(root)), n);
    for (i = 0; i < n; i++) {
        CHECK(t, ctfx_member_is_bytes(json_at(events_of(root), i), "name", want[i]->name, strlen(want[i]->name)));
    }
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "name", "First"));
    CHECK(t, ctfx_member_is(json_at(events_of(root), 1), "name", "A"));
}

static void t_past_event_is_excluded_and_one_ending_now_is_included(ctest_t *t) {
    const json_value_t *root;
    setup();
    ctfx_add(1, 100, 499, 1, "Over", "");
    ctfx_add(2, 100, 500, 1, "Ends now", "");
    ctfx_add(3, 600, 700, 1, "Ahead", "");
    ctfx_set_now(500);
    root = call_ok(t, NULL);
    CHECK_EQ_I64(t, ctfx_member_int(root, "count"), 2);
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "name", "Ends now"));
    CHECK(t, ctfx_member_is(json_at(events_of(root), 1), "name", "Ahead"));
}

static void t_only_published_events_are_listed(ctest_t *t) {
    cal_event_core_t draft;
    setup();
    draft = ctfx_core(1, 100, 900, 1);
    draft.status = 0;
    ctfx_put(&draft, "Draft", 5, "");
    ctfx_add(2, 100, 900, 1, "Public", "");
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, NULL), "count"), 1);
}

static void t_brand_filter_ignores_letter_case(ctest_t *t) {
    const json_value_t *root;
    setup();
    ctfx_add(1, 100, 900, 1, "Party one", "");
    ctfx_add(2, 200, 900, 2, "Quiet one", "");
    root = call_ok(t, "{\"brand\":\"pARTY hALL\"}");
    CHECK_EQ_I64(t, ctfx_member_int(root, "count"), 1);
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "name", "Party one"));
    root = call_ok(t, "{\"brand\":\"QUIET ROOM\"}");
    CHECK_EQ_I64(t, ctfx_member_int(root, "count"), 1);
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "name", "Quiet one"));
}

static void t_brand_filter_matches_a_co_organizer(ctest_t *t) {
    cal_event_core_t shared;
    const json_value_t *root;
    setup();
    shared = ctfx_core(1, 100, 900, 1);
    shared.extra_brands = 2;
    ctfx_put(&shared, "Shared night", 12, "");
    ctfx_add(2, 200, 900, 1, "Party only", "");
    root = call_ok(t, "{\"brand\":\"quiet room\"}");
    CHECK_EQ_I64(t, ctfx_member_int(root, "count"), 1);
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "name", "Shared night"));
    CHECK(t, ctfx_member_is(json_at(events_of(root), 0), "brand", "Party Hall"));
}

static void t_brand_filter_and_limit_work_together(ctest_t *t) {
    setup();
    add_many(10);
    ctfx_add(100, 10, 5000, 2, "Quiet one", "");
    CHECK_EQ_I64(t, ctfx_member_int(call_ok(t, "{\"brand\":\"Party Hall\",\"limit\":4}"), "count"), 4);
}

static void t_every_field_of_an_event_is_reported(ctest_t *t) {
    static const expected_t x = {"Spring social", "2026-12-05T20:00:00Z", "2026-12-06T02:00:00Z", "Party Hall",
                                 "social", "https://events.example/e/spring", true};
    cal_event_core_t c;
    setup();
    c = ctfx_core(1, 1796500800, 1796522400, 1);
    c.kind = 2;
    c.flags = 1;
    ctfx_put(&c, "Spring social", 13, "spring");
    expect_event(t, call_ok(t, NULL), 0, &x);
}

static void t_kind_values_are_none_party_social_education(ctest_t *t) {
    static const char *const names[] = {"none", "party", "social", "education"};
    const json_value_t *root;
    cal_event_core_t c;
    unsigned k;
    setup();
    for (k = 0; k < 4; k++) {
        c = ctfx_core(k + 1, 100 + (int64_t)k, 900, 1);
        c.kind = (uint8_t)k;
        ctfx_put(&c, "Kind check", 10, "");
    }
    root = call_ok(t, NULL);
    for (k = 0; k < 4; k++) CHECK(t, ctfx_member_is(json_at(events_of(root), k), "kind", names[k]));
}

static void t_sold_out_is_a_boolean_in_both_states(ctest_t *t) {
    const json_value_t *root;
    cal_event_core_t c;
    setup();
    c = ctfx_core(1, 100, 900, 1);
    c.flags = 1;
    ctfx_put(&c, "Full", 4, "");
    ctfx_add(2, 200, 900, 1, "Open", "");
    root = call_ok(t, NULL);
    CHECK(t, ctfx_member_bool(json_at(events_of(root), 0), "sold_out"));
    CHECK(t, !ctfx_member_bool(json_at(events_of(root), 1), "sold_out"));
    CHECK(t, json_type(ctfx_member(json_at(events_of(root), 1), "sold_out")) == JSON_BOOL);
}

static void t_url_is_omitted_without_slug_or_without_url_base(ctest_t *t) {
    static const expected_t with_url = {"A", "1970-01-01T00:01:40Z", "1970-01-01T00:15:00Z", "Party Hall", "party",
                                        "https://events.example/e/slug-a", false};
    static const expected_t no_slug = {"B", "1970-01-01T00:03:20Z", "1970-01-01T00:15:00Z", "Party Hall", "party",
                                       NULL, false};
    static const expected_t no_base = {"C", "1970-01-01T00:05:00Z", "1970-01-01T00:15:00Z", "Quiet Room", "party",
                                       NULL, false};
    const json_value_t *root;
    setup();
    ctfx_add(1, 100, 900, 1, "A", "slug-a");
    ctfx_add(2, 200, 900, 1, "B", "");
    ctfx_add(3, 300, 900, 2, "C", "slug-c");
    root = call_ok(t, NULL);
    expect_event(t, root, 0, &with_url);
    expect_event(t, root, 1, &no_slug);
    expect_event(t, root, 2, &no_base);
}

static void t_event_of_an_unset_brand_has_an_empty_brand_and_no_url(ctest_t *t) {
    const json_value_t *e;
    setup();
    ctfx_add(1, 100, 900, 5, "Orphan", "slug");
    e = json_at(events_of(call_ok(t, NULL)), 0);
    CHECK(t, ctfx_member_is(e, "brand", ""));
    CHECK(t, ctfx_member(e, "url") == NULL);
}

static void t_a_full_url_base_and_slug_fit(ctest_t *t) {
    char base[41], slug[57], want[100];
    setup();
    memset(base, 'b', 40);
    base[40] = '\0';
    memset(slug, 's', 56);
    slug[56] = '\0';
    ctfx_set_brand(3, "Wide Brand", base);
    ctfx_add(1, 100, 900, 3, "Wide", slug);
    strcpy(want, base);
    strcat(want, slug);
    CHECK(t, ctfx_member_is(json_at(events_of(call_ok(t, NULL)), 0), "url", want));
}

CTEST_SUITE("caltool_list", { "empty_calendar_gives_zero_events", t_empty_calendar_gives_zero_events },
            { "default_limit_is_twenty", t_default_limit_is_twenty },
            { "limit_one_returns_the_first_event", t_limit_one_returns_the_first_event },
            { "limit_fifty_returns_fifty", t_limit_fifty_returns_fifty },
            { "fewer_events_than_the_limit", t_fewer_events_than_the_limit },
            { "events_come_in_cal_upcoming_order", t_events_come_in_cal_upcoming_order },
            { "past_event_is_excluded_and_one_ending_now_is_included",
              t_past_event_is_excluded_and_one_ending_now_is_included },
            { "only_published_events_are_listed", t_only_published_events_are_listed },
            { "brand_filter_ignores_letter_case", t_brand_filter_ignores_letter_case },
            { "brand_filter_matches_a_co_organizer", t_brand_filter_matches_a_co_organizer },
            { "brand_filter_and_limit_work_together", t_brand_filter_and_limit_work_together },
            { "every_field_of_an_event_is_reported", t_every_field_of_an_event_is_reported },
            { "kind_values_are_none_party_social_education", t_kind_values_are_none_party_social_education },
            { "sold_out_is_a_boolean_in_both_states", t_sold_out_is_a_boolean_in_both_states },
            { "url_is_omitted_without_slug_or_without_url_base", t_url_is_omitted_without_slug_or_without_url_base },
            { "event_of_an_unset_brand_has_an_empty_brand_and_no_url",
              t_event_of_an_unset_brand_has_an_empty_brand_and_no_url },
            { "a_full_url_base_and_slug_fit", t_a_full_url_base_and_slug_fit })
