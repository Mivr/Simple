#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
unsigned cfx_react(const cal_slice_t *s, const ev_t *cmd, ev_t *out, uint8_t cap);
unsigned cfx_import(cal_slice_t *s, const ev_t *cmd, ev_t *out);
uint8_t cfx_reason(const ev_t *e);
void cfx_set_brand(cal_slice_t *s, uint8_t brand);
void cfx_set_event(cal_slice_t *s, const cal_event_core_t *c);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);

static cal_slice_t g_s;
static ev_t g_out[8];

static void reset_with_brand_one(void) {
    memset(&g_s, 0, sizeof g_s);
    memset(g_out, 0, sizeof g_out);
    cfx_set_brand(&g_s, 1);
}

static unsigned put_core(const cal_event_core_t *c) {
    ev_t e = cfx_ev(CAL_PUT_EVENT, c, sizeof *c);
    return cfx_import(&g_s, &e, g_out);
}

static unsigned put_text(uint16_t type, const cal_event_text_t *x) {
    ev_t e = cfx_ev(type, x, sizeof *x);
    return cfx_import(&g_s, &e, g_out);
}

static unsigned put_brand(const cal_brand_t *b) {
    ev_t e = cfx_ev(CAL_PUT_BRAND, b, sizeof *b);
    return cfx_import(&g_s, &e, g_out);
}

static bool rejected_with(unsigned emitted, uint8_t reason) {
    return emitted == 1 && g_out[0].h.type == CAL_REJECTED && cfx_reason(&g_out[0]) == reason;
}

static unsigned import_one_full_event(unsigned n, const char *name) {
    cal_brand_t b = cfx_brand(2, "Second Brand", "https://events.example/e/");
    cal_event_core_t c = cfx_core(n, 1000, 2000, 2);
    cal_event_text_t nm = cfx_text(n, name), sl = cfx_text(n, "invented-slug");
    unsigned total = put_brand(&b);
    total += put_core(&c);
    total += put_text(CAL_PUT_NAME, &nm);
    total += put_text(CAL_PUT_SLUG, &sl);
    return total;
}

static void t_first_import_emits_one_fact_per_command(ctest_t *t) {
    cal_event_core_t c = cfx_core(1, 1000, 2000, 1);
    cal_event_text_t nm = cfx_text(1, "Invented Night");
    ev_t cmd = cfx_ev(CAL_PUT_EVENT, &c, sizeof c);
    reset_with_brand_one();
    cmd.h.corr = 77;
    CHECK_EQ_U64(t, cfx_import(&g_s, &cmd, g_out), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SET);
    CHECK_EQ_U64(t, g_out[0].h.corr, 77);
    CHECK_EQ_MEM(t, g_out[0].p.b, sizeof c, &c, sizeof c);
    CHECK_EQ_U64(t, put_text(CAL_PUT_NAME, &nm), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_NAMED);
    CHECK_EQ_U64(t, put_text(CAL_PUT_SLUG, &nm), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SLUGGED);
    CHECK_EQ_STR(t, cfx_entry(&g_s, 1)->name, "Invented Night");
}

static void t_identical_second_import_emits_nothing(ctest_t *t) {
    reset_with_brand_one();
    CHECK_EQ_U64(t, import_one_full_event(3, "Repeat Night"), 4);
    CHECK_EQ_U64(t, import_one_full_event(3, "Repeat Night"), 0);
    CHECK_EQ_U64(t, g_s.n_events, 1);
}

static void t_changed_field_emits_exactly_that_fact(ctest_t *t) {
    cal_event_core_t c = cfx_core(3, 1000, 2500, 2);
    cal_brand_t b = cfx_brand(2, "Second Brand", "https://other.example/e/");
    reset_with_brand_one();
    CHECK_EQ_U64(t, import_one_full_event(3, "Old Name"), 4);
    CHECK_EQ_U64(t, import_one_full_event(3, "New Name"), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_NAMED);
    CHECK_EQ_STR(t, cfx_entry(&g_s, 3)->name, "New Name");
    CHECK_EQ_U64(t, put_core(&c), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SET);
    CHECK_EQ_I64(t, cfx_entry(&g_s, 3)->core.end_utc, 2500);
    CHECK_EQ_U64(t, put_brand(&b), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_BRAND_SET);
}

static void t_brand_out_of_range_or_unset_is_bad_brand(ctest_t *t) {
    cal_event_core_t zero = cfx_core(1, 0, 1, 0), nine = cfx_core(1, 0, 1, 9), unset = cfx_core(1, 0, 1, 2);
    cal_event_core_t co = cfx_core(1, 0, 1, 1);
    cal_brand_t b0 = cfx_brand(0, "Zero", ""), b9 = cfx_brand(9, "Nine", "");
    reset_with_brand_one();
    co.extra_brands = 0x04;
    CHECK(t, rejected_with(put_core(&zero), CAL_REJECT_BAD_BRAND));
    CHECK(t, rejected_with(put_core(&nine), CAL_REJECT_BAD_BRAND));
    CHECK(t, rejected_with(put_core(&unset), CAL_REJECT_BAD_BRAND));
    CHECK(t, rejected_with(put_core(&co), CAL_REJECT_BAD_BRAND));
    CHECK(t, rejected_with(put_brand(&b0), CAL_REJECT_BAD_BRAND));
    CHECK(t, rejected_with(put_brand(&b9), CAL_REJECT_BAD_BRAND));
    CHECK_EQ_U64(t, g_out[0].p.b[0], 9);
    CHECK_EQ_U64(t, g_s.n_events, 0);
    CHECK_EQ_U64(t, g_s.n_rejected, 6);
}

static void t_end_before_start_is_bad_time(ctest_t *t) {
    cal_event_core_t bad = cfx_core(1, 2000, 1999, 1), instant = cfx_core(2, 2000, 2000, 1);
    reset_with_brand_one();
    CHECK(t, rejected_with(put_core(&bad), CAL_REJECT_BAD_TIME));
    CHECK_EQ_MEM(t, g_out[0].p.b, 16, bad.id, 16);
    CHECK_EQ_U64(t, put_core(&instant), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_SET);
}

static void t_malformed_core_bytes_are_bad_text(ctest_t *t) {
    cal_event_core_t r = cfx_core(1, 0, 1, 1), st = r, kd = r, fl = r, ok = r;
    reset_with_brand_one();
    r.reserved[2] = 1;
    st.status = 5;
    kd.kind = 4;
    fl.flags = 0x02;
    ok.status = 4;
    ok.kind = 3;
    ok.flags = 0x01;
    CHECK(t, rejected_with(put_core(&r), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_core(&st), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_core(&kd), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_core(&fl), CAL_REJECT_BAD_TEXT));
    CHECK_EQ_U64(t, put_core(&ok), 1);
}

static unsigned put_name_bytes(const uint8_t *bytes, size_t n) {
    cal_event_text_t x = cfx_text(1, "");
    memcpy(x.text, bytes, n);
    return put_text(CAL_PUT_NAME, &x);
}

static void t_invalid_utf8_or_bytes_after_nul_are_bad_text(ctest_t *t) {
    static const uint8_t lone[] = {'a', 0xFF}, overlong[] = {0xC0, 0xAF}, surrogate[] = {0xED, 0xA0, 0x80};
    static const uint8_t above[] = {0xF4, 0x90, 0x80, 0x80}, cut[] = {0xE2, 0x82}, after[] = {'a', 0, 'b'};
    reset_with_brand_one();
    CHECK(t, rejected_with(put_name_bytes(lone, sizeof lone), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_name_bytes(overlong, sizeof overlong), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_name_bytes(surrogate, sizeof surrogate), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_name_bytes(above, sizeof above), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_name_bytes(cut, sizeof cut), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_name_bytes(after, sizeof after), CAL_REJECT_BAD_TEXT));
    CHECK_EQ_U64(t, g_s.n_events, 0);
}

static void t_multibyte_and_unterminated_full_text_are_accepted(ctest_t *t) {
    static const uint8_t mixed[] = {'C', 'a', 'f', 0xC3, 0xA9, ' ', 0xE2, 0x82, 0xAC, ' ', 0xF0, 0x9F, 0x8E, 0xB5};
    uint8_t full[CAL_TEXT], cut_at_end[CAL_TEXT];
    reset_with_brand_one();
    memset(full, 'z', sizeof full);
    memcpy(cut_at_end, full, sizeof full);
    cut_at_end[CAL_TEXT - 1] = 0xC3;
    CHECK_EQ_U64(t, put_name_bytes(mixed, sizeof mixed), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_NAMED);
    CHECK_EQ_U64(t, put_name_bytes(full, sizeof full), 1);
    CHECK_EQ_U64(t, g_out[0].h.type, CAL_EVENT_NAMED);
    CHECK(t, rejected_with(put_name_bytes(cut_at_end, sizeof cut_at_end), CAL_REJECT_BAD_TEXT));
}

static void t_malformed_brand_bytes_are_bad_text(ctest_t *t) {
    cal_brand_t r = cfx_brand(3, "Third", "https://events.example/e/"), nm = r, url = r;
    reset_with_brand_one();
    r.reserved[0] = 1;
    nm.name[27] = 'x';
    url.url_base[0] = (char)0xFE;
    CHECK(t, rejected_with(put_brand(&r), CAL_REJECT_BAD_TEXT));
    CHECK_EQ_U64(t, g_out[0].p.b[0], 3);
    CHECK(t, rejected_with(put_brand(&nm), CAL_REJECT_BAD_TEXT));
    CHECK(t, rejected_with(put_brand(&url), CAL_REJECT_BAD_TEXT));
    CHECK_EQ_U64(t, g_s.brand[2].brand, 0);
}

CTEST_SUITE("cal_react",
    {"first_import_emits_one_fact_per_command", t_first_import_emits_one_fact_per_command},
    {"identical_second_import_emits_nothing", t_identical_second_import_emits_nothing},
    {"changed_field_emits_exactly_that_fact", t_changed_field_emits_exactly_that_fact},
    {"brand_out_of_range_or_unset_is_bad_brand", t_brand_out_of_range_or_unset_is_bad_brand},
    {"end_before_start_is_bad_time", t_end_before_start_is_bad_time},
    {"malformed_core_bytes_are_bad_text", t_malformed_core_bytes_are_bad_text},
    {"invalid_utf8_or_bytes_after_nul_are_bad_text", t_invalid_utf8_or_bytes_after_nul_are_bad_text},
    {"multibyte_and_unterminated_full_text_are_accepted", t_multibyte_and_unterminated_full_text_are_accepted},
    {"malformed_brand_bytes_are_bad_text", t_malformed_brand_bytes_are_bad_text})
