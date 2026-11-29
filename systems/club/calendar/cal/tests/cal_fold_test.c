#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/calendar/cal/cal.h"

void cfx_id(uint8_t *id, unsigned n);
cal_event_core_t cfx_core(unsigned n, int64_t start, int64_t end, uint8_t brand);
cal_event_text_t cfx_text(unsigned n, const char *text);
cal_brand_t cfx_brand(uint8_t brand, const char *name, const char *url);
ev_t cfx_ev(uint16_t type, const void *payload, size_t n);
const cal_entry_t *cfx_entry(const cal_slice_t *s, unsigned n);

static cal_slice_t g_a, g_b, g_empty;

static void reset(void) {
    memset(&g_a, 0, sizeof g_a);
    memset(&g_b, 0, sizeof g_b);
    memset(&g_empty, 0, sizeof g_empty);
}

static ev_t core_fact(unsigned n, int64_t start) {
    cal_event_core_t c = cfx_core(n, start, start + 3600, 1);
    return cfx_ev(CAL_EVENT_SET, &c, sizeof c);
}

static ev_t text_fact(uint16_t type, unsigned n, const char *text) {
    cal_event_text_t x = cfx_text(n, text);
    return cfx_ev(type, &x, sizeof x);
}

static ev_t removed_fact(unsigned n) {
    cal_event_id_t r;
    cfx_id(r.id, n);
    return cfx_ev(CAL_EVENT_REMOVED, &r, sizeof r);
}

static ev_t rejected_fact(unsigned n, uint8_t reason) {
    cal_rejected_t r;
    memset(&r, 0, sizeof r);
    cfx_id(r.id, n);
    r.reason = reason;
    return cfx_ev(CAL_REJECTED, &r, sizeof r);
}

static void t_event_set_stores_the_core(ctest_t *t) {
    ev_t e = core_fact(7, 1000);
    cal_event_core_t c = cfx_core(7, 1000, 4600, 1);
    reset();
    cal_fold(&g_a, &e);
    CHECK_EQ_U64(t, g_a.n_events, 1);
    CHECK(t, cfx_entry(&g_a, 7) != NULL);
    CHECK_EQ_MEM(t, &cfx_entry(&g_a, 7)->core, sizeof c, &c, sizeof c);
}

static void t_named_and_slugged_store_the_text(ctest_t *t) {
    ev_t n = text_fact(CAL_EVENT_NAMED, 3, "Invented Night");
    ev_t s = text_fact(CAL_EVENT_SLUGGED, 3, "invented-night");
    reset();
    cal_fold(&g_a, &n);
    cal_fold(&g_a, &s);
    CHECK_EQ_U64(t, g_a.n_events, 1);
    CHECK_EQ_STR(t, cfx_entry(&g_a, 3)->name, "Invented Night");
    CHECK_EQ_STR(t, cfx_entry(&g_a, 3)->slug, "invented-night");
    CHECK_EQ_U64(t, cfx_entry(&g_a, 3)->core.status, 0);
}

static void t_brand_set_fills_slot_brand_minus_one(ctest_t *t) {
    cal_brand_t b = cfx_brand(3, "Third Brand", "https://events.example/e/");
    ev_t e = cfx_ev(CAL_BRAND_SET, &b, sizeof b);
    reset();
    cal_fold(&g_a, &e);
    CHECK_EQ_MEM(t, &g_a.brand[2], sizeof b, &b, sizeof b);
    CHECK_EQ_U64(t, g_a.brand[0].brand, 0);
}

static void t_brand_set_out_of_range_is_counted_not_stored(ctest_t *t) {
    cal_brand_t b = cfx_brand(9, "Ninth", "");
    ev_t e = cfx_ev(CAL_BRAND_SET, &b, sizeof b);
    reset();
    cal_fold(&g_a, &e);
    CHECK_EQ_U64(t, g_a.n_rejected, 1);
    CHECK_EQ_MEM(t, g_a.brand, sizeof g_a.brand, g_empty.brand, sizeof g_empty.brand);
}

static void t_event_removed_clears_the_entry(ctest_t *t) {
    ev_t set = core_fact(5, 100), gone = removed_fact(5), other = removed_fact(6);
    reset();
    cal_fold(&g_a, &set);
    cal_fold(&g_a, &other);
    CHECK_EQ_U64(t, g_a.n_events, 1);
    cal_fold(&g_a, &gone);
    CHECK_EQ_U64(t, g_a.n_events, 0);
    CHECK(t, cfx_entry(&g_a, 5) == NULL);
    CHECK_EQ_MEM(t, &g_a, sizeof g_a, &g_empty, sizeof g_empty);
}

static void t_rejected_is_counted(ctest_t *t) {
    ev_t r = rejected_fact(1, CAL_REJECT_BAD_TIME);
    reset();
    cal_fold(&g_a, &r);
    cal_fold(&g_a, &r);
    CHECK_EQ_U64(t, g_a.n_rejected, 2);
    CHECK_EQ_U64(t, g_a.n_events, 0);
}

static void t_state_facts_applied_twice_equal_once(ctest_t *t) {
    cal_brand_t b = cfx_brand(1, "One", "https://events.example/e/");
    static ev_t facts[5];
    unsigned i;
    facts[0] = cfx_ev(CAL_BRAND_SET, &b, sizeof b);
    facts[1] = core_fact(2, 500);
    facts[2] = text_fact(CAL_EVENT_NAMED, 2, "Two");
    facts[3] = text_fact(CAL_EVENT_SLUGGED, 2, "two");
    facts[4] = removed_fact(9);
    reset();
    for (i = 0; i < 5; i++) {
        cal_fold(&g_a, &facts[i]);
        cal_fold(&g_b, &facts[i]);
        cal_fold(&g_b, &facts[i]);
        CHECK_EQ_MEM(t, &g_a, sizeof g_a, &g_b, sizeof g_b);
    }
}

static void fold_in_order(cal_slice_t *s, const ev_t *facts, const unsigned *order) {
    unsigned i;
    memset(s, 0, sizeof *s);
    for (i = 0; i < 3; i++) cal_fold(s, &facts[order[i]]);
}

static void t_core_name_slug_order_does_not_matter(ctest_t *t) {
    static const unsigned orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    static ev_t facts[3];
    unsigned k;
    facts[0] = core_fact(4, 900);
    facts[1] = text_fact(CAL_EVENT_NAMED, 4, "Four");
    facts[2] = text_fact(CAL_EVENT_SLUGGED, 4, "four");
    reset();
    fold_in_order(&g_a, facts, orders[0]);
    for (k = 1; k < 6; k++) {
        fold_in_order(&g_b, facts, orders[k]);
        CHECK_EQ_MEM(t, &g_a, sizeof g_a, &g_b, sizeof g_b);
    }
    CHECK_EQ_U64(t, g_a.n_events, 1);
}

static void t_full_calendar_drops_and_counts_a_new_id(ctest_t *t) {
    unsigned i;
    ev_t extra = core_fact(CAL_EVENTS_CAP, 1), name = text_fact(CAL_EVENT_NAMED, CAL_EVENTS_CAP, "x");
    ev_t known = text_fact(CAL_EVENT_NAMED, 0, "known");
    reset();
    for (i = 0; i < CAL_EVENTS_CAP; i++) {
        ev_t e = core_fact(i, (int64_t)i);
        cal_fold(&g_a, &e);
    }
    CHECK_EQ_U64(t, g_a.n_events, CAL_EVENTS_CAP);
    cal_fold(&g_a, &extra);
    cal_fold(&g_a, &name);
    CHECK_EQ_U64(t, g_a.n_events, CAL_EVENTS_CAP);
    CHECK_EQ_U64(t, g_a.n_rejected, 2);
    CHECK(t, cfx_entry(&g_a, CAL_EVENTS_CAP) == NULL);
    cal_fold(&g_a, &known);
    CHECK_EQ_STR(t, cfx_entry(&g_a, 0)->name, "known");
}

static void t_commands_and_unknown_types_are_ignored(ctest_t *t) {
    cal_event_core_t c = cfx_core(1, 10, 20, 1);
    ev_t cmd = cfx_ev(CAL_PUT_EVENT, &c, sizeof c), odd = core_fact(1, 10);
    odd.h.type = 0x0999;
    reset();
    cal_fold(&g_a, &cmd);
    cal_fold(&g_a, &odd);
    cal_fold(&g_a, NULL);
    cal_fold(NULL, &cmd);
    CHECK_EQ_MEM(t, &g_a, sizeof g_a, &g_empty, sizeof g_empty);
}

static void t_wrong_version_fact_is_ignored(ctest_t *t) {
    ev_t e = core_fact(1, 10);
    e.h.ver = 2;
    reset();
    cal_fold(&g_a, &e);
    CHECK_EQ_MEM(t, &g_a, sizeof g_a, &g_empty, sizeof g_empty);
}

CTEST_SUITE("cal_fold",
    {"event_set_stores_the_core", t_event_set_stores_the_core},
    {"named_and_slugged_store_the_text", t_named_and_slugged_store_the_text},
    {"brand_set_fills_slot_brand_minus_one", t_brand_set_fills_slot_brand_minus_one},
    {"brand_set_out_of_range_is_counted_not_stored", t_brand_set_out_of_range_is_counted_not_stored},
    {"event_removed_clears_the_entry", t_event_removed_clears_the_entry},
    {"rejected_is_counted", t_rejected_is_counted},
    {"state_facts_applied_twice_equal_once", t_state_facts_applied_twice_equal_once},
    {"core_name_slug_order_does_not_matter", t_core_name_slug_order_does_not_matter},
    {"full_calendar_drops_and_counts_a_new_id", t_full_calendar_drops_and_counts_a_new_id},
    {"commands_and_unknown_types_are_ignored", t_commands_and_unknown_types_are_ignored},
    {"wrong_version_fact_is_ignored", t_wrong_version_fact_is_ignored})
