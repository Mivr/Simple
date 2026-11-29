#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/reservations/resv/tests/rvfx.h"

static rvfx_store_t g_st, g_before;

static void open_night(void) {
    rvfx_reset(&g_st);
    (void)rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END);
}

static uint8_t refusal(uint16_t type, const void *payload, size_t n) {
    uint8_t reason;
    if (rvfx_send(&g_st, type, payload, n) == 0) return 0;
    reason = rvfx_reason(rvfx_fact(0));
    return reason == RVFX_NO_FACT ? 0 : reason;
}

static uint8_t put_refusal(resv_core_t c) {
    return refusal(RESV_PUT, &c, sizeof c);
}

static resv_core_t row(void) {
    return rvfx_core(1, 1, "booth-1", 4, 1290);
}

enum { NO_ID, NO_EVENT, BAD_STATUS, NO_PARTY, LATE, BAD_LANG, BAD_TEXTS, RESERVED, NO_TIME, UPDATED_FIRST, KINDS };

static resv_core_t broken_row(int kind) {
    resv_core_t c = row();
    switch (kind) {
    case NO_ID: memset(c.id, 0, 16); break;
    case NO_EVENT: memset(c.event, 0, 16); break;
    case BAD_STATUS: c.status = RESV_NOT_BOOKED; break;
    case NO_PARTY: c.party = 0; break;
    case LATE: c.arrival_min = RESV_ARRIVAL_MIRROR_MAX + 1; break;
    case BAD_LANG: c.lang[1] = '1'; break;
    case BAD_TEXTS: c.texts = 32; break;
    case RESERVED: c.reserved = 1; break;
    case NO_TIME: c.created_utc = 0; c.updated_utc = 0; break;
    default: c.updated_utc = c.created_utc - 1; break;
    }
    return c;
}

static void t_put_refuses_each_malformed_field(ctest_t *t) {
    int kind;
    open_night();
    for (kind = NO_ID; kind < KINDS; kind++) CHECK_EQ_U64(t, put_refusal(broken_row(kind)), RESV_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, g_st.core.n_rejected, KINDS);
    CHECK_EQ_U64(t, g_st.core.n_records, 0);
}

static void t_put_accepts_the_edges_of_the_mirror_ranges(ctest_t *t) {
    resv_core_t c = row();
    open_night();
    c.party = 255;
    c.arrival_min = RESV_ARRIVAL_MIRROR_MAX;
    c.lang[0] = 0;
    c.lang[1] = 0;
    memcpy(c.table, "abcdefghijklmnop", 16);
    CHECK_EQ_U64(t, put_refusal(c), 0);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_SET);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.corr, 77);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.mono_ms, 5000);
}

static void t_put_refuses_bad_tables_after_bad_fields(ctest_t *t) {
    resv_core_t c = row();
    open_night();
    memset(c.table, 0, 16);
    CHECK_EQ_U64(t, put_refusal(c), RESV_REJECT_BAD_TABLE);
    c.table[0] = (char)0xFF;
    CHECK_EQ_U64(t, put_refusal(c), RESV_REJECT_BAD_TABLE);
    memcpy(c.table, "b1\0x", 4);
    CHECK_EQ_U64(t, put_refusal(c), RESV_REJECT_BAD_TABLE);
    c.party = 0;
    CHECK_EQ_U64(t, put_refusal(c), RESV_REJECT_BAD_FIELD);
    CHECK_EQ_U64(t, rvfx_rejected(rvfx_fact(0))->command, RESV_PUT);
    CHECK(t, memcmp(rvfx_rejected(rvfx_fact(0))->id, c.id, 16) == 0);
}

static void t_put_cancelled_checks_in_order_and_stores_once(ctest_t *t) {
    resv_core_t c = row();
    resv_cancelled_t k = {{0}, RVFX_NOW};
    open_night();
    CHECK_EQ_U64(t, refusal(RESV_PUT_CANCELLED, &k, sizeof k), RESV_REJECT_BAD_FIELD);
    rvfx_id(k.id, 1);
    k.cancelled_utc = 0;
    CHECK_EQ_U64(t, refusal(RESV_PUT_CANCELLED, &k, sizeof k), RESV_REJECT_BAD_FIELD);
    k.cancelled_utc = RVFX_NOW;
    CHECK_EQ_U64(t, refusal(RESV_PUT_CANCELLED, &k, sizeof k), RESV_REJECT_UNKNOWN);
    (void)rvfx_put(&g_st, &c);
    CHECK_EQ_U64(t, refusal(RESV_PUT_CANCELLED, &k, sizeof k), RESV_REJECT_NOT_CANCELLED);
    c.status = RESV_CANCELLED;
    (void)rvfx_put(&g_st, &c);
    CHECK_EQ_U64(t, rvfx_send(&g_st, RESV_PUT_CANCELLED, &k, sizeof k), 1);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_CANCELLED_AT);
    CHECK_EQ_U64(t, rvfx_send(&g_st, RESV_PUT_CANCELLED, &k, sizeof k), 0);
    CHECK_EQ_I64(t, rvfx_view(&g_st, 1)->cancelled_utc, RVFX_NOW);
}

static void t_drop_refuses_a_zero_id_and_ignores_an_unknown_one(ctest_t *t) {
    resv_id_t d;
    open_night();
    memset(&d, 0, sizeof d);
    CHECK_EQ_U64(t, refusal(RESV_DROP, &d, sizeof d), RESV_REJECT_BAD_FIELD);
    rvfx_id(d.id, 1);
    CHECK_EQ_U64(t, rvfx_send(&g_st, RESV_DROP, &d, sizeof d), 0);
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_send(&g_st, RESV_DROP, &d, sizeof d), 1);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_REMOVED);
    CHECK_EQ_U64(t, rvfx_send(&g_st, RESV_DROP, &d, sizeof d), 0);
}

static uint8_t text_refusal(unsigned resv, uint8_t field, const char *text, size_t part) {
    uint8_t id[16];
    textparts_part_t p;
    rvfx_id(id, resv);
    p = rvfx_part(id, field, text, part);
    return refusal(RESV_PUT_TEXT, &p, sizeof p);
}

static void t_put_text_checks_in_order(ctest_t *t) {
    uint8_t id[16];
    textparts_part_t p;
    resv_core_t c = row();
    open_night();
    rvfx_id(id, 1);
    p = rvfx_part(id, RESV_TEXT_NAME, "Mira Example", 0);
    p.len = 0;
    CHECK_EQ_U64(t, refusal(RESV_PUT_TEXT, &p, sizeof p), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, text_refusal(1, 6, "Mira Example", 0), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, text_refusal(1, RESV_TEXT_NAME, "Mira Example", 0), RESV_REJECT_UNKNOWN);
    c.texts = RESV_T_NAME | RESV_T_NOTES;
    (void)rvfx_put(&g_st, &c);
    CHECK_EQ_U64(t, text_refusal(1, RESV_TEXT_PHONE, "+000 000 0101", 0), RESV_REJECT_BAD_TEXT);
    CHECK_EQ_U64(t, text_refusal(1, RESV_TEXT_NOTES, rvfx_fill(120, 'n'), 1), RESV_REJECT_TEXT_ORDER);
    CHECK_EQ_U64(t, rvfx_rejected(rvfx_fact(0))->field, RESV_TEXT_NOTES);
    CHECK_EQ_U64(t, text_refusal(1, RESV_TEXT_NAME, rvfx_fill(129, 'm'), 0), 0);
    CHECK_EQ_U64(t, text_refusal(1, RESV_TEXT_NAME, rvfx_fill(129, 'm'), 1), 0);
    CHECK_EQ_U64(t, text_refusal(1, RESV_TEXT_NAME, rvfx_fill(129, 'm'), 2), RESV_REJECT_BAD_TEXT);
}

static resv_core_t full_row(void) {
    resv_core_t c = row();
    c.status = RESV_CANCELLED;
    c.texts = RESV_T_NAME | RESV_T_PHONE | RESV_T_REASON;
    return c;
}

static unsigned pull_full_row(void) {
    resv_core_t c = full_row();
    resv_cancelled_t k = {{0}, RVFX_NOW - 600};
    rvfx_texts_t texts = {{"Mira Example", "+000 000 0101", NULL, NULL, "Guest called to cancel"}};
    unsigned facts = rvfx_put(&g_st, &c);
    rvfx_id(k.id, 1);
    facts += rvfx_send(&g_st, RESV_PUT_CANCELLED, &k, sizeof k);
    return facts + rvfx_put_texts(&g_st, c.id, &texts);
}

static void t_a_row_put_twice_appends_nothing_the_second_time(ctest_t *t) {
    open_night();
    CHECK_EQ_U64(t, pull_full_row(), 1 + 1 + 3);
    g_before = g_st;
    CHECK_EQ_U64(t, pull_full_row(), 0);
    CHECK_EQ_MEM(t, &g_st.core, sizeof g_st.core, &g_before.core, sizeof g_before.core);
    CHECK_EQ_MEM(t, &g_st.texts, sizeof g_st.texts, &g_before.texts, sizeof g_before.texts);
}

static void t_a_text_is_cleared_by_its_texts_bit(ctest_t *t) {
    resv_core_t c = full_row();
    open_night();
    (void)pull_full_row();
    c.texts = RESV_T_NAME | RESV_T_REASON;
    c.updated_utc++;
    CHECK_EQ_U64(t, rvfx_put(&g_st, &c), 2);
    CHECK_EQ_U64(t, rvfx_text(&g_st, 1, RESV_TEXT_PHONE).len, 0);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NAME), "Mira Example"));
    CHECK_EQ_U64(t, g_st.texts.used, RESV_BLOB_HEADER + 12 + 22);
}

static void t_a_changed_third_part_is_the_only_part_emitted(ctest_t *t) {
    char notes[157];
    resv_core_t c = row();
    uint8_t id[16];
    open_night();
    memset(notes, 'a', 156);
    notes[156] = '\0';
    c.texts = RESV_T_NOTES;
    (void)rvfx_put(&g_st, &c);
    rvfx_id(id, 1);
    CHECK_EQ_U64(t, rvfx_send_text(&g_st, RESV_PUT_TEXT, id, RESV_TEXT_NOTES, notes), 3);
    notes[150] = 'z';
    CHECK_EQ_U64(t, rvfx_send_text(&g_st, RESV_PUT_TEXT, id, RESV_TEXT_NOTES, notes), 1);
    CHECK_EQ_U64(t, rvfx_fact(0)->h.type, RESV_TEXT_SET);
    CHECK(t, rvfx_str_is(rvfx_text(&g_st, 1, RESV_TEXT_NOTES), notes));
    CHECK_EQ_U64(t, g_st.texts.n_refused, 0);
}

static void t_no_changed_outside_on_first_sight_or_for_a_new_records_texts(ctest_t *t) {
    open_night();
    CHECK_EQ_U64(t, rvfx_seed_row(&g_st, 1, 1, "booth-1"), 4);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, 0);
    CHECK_EQ_I64(t, rvfx_view(&g_st, 1)->outside_utc, 0);
}

static void t_a_changed_text_alone_is_a_change_outside(ctest_t *t) {
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    rvfx_texts_t texts = {{"Mira Example", "+000 000 0202", "mira@example.com", NULL, NULL}};
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    c.updated_utc = RVFX_NOW;
    CHECK_EQ_U64(t, rvfx_put_row(&g_st, &c, &texts), 1 + 2);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, RESV_F_GUEST);
    CHECK_EQ_I64(t, rvfx_view(&g_st, 1)->outside_utc, RVFX_NOW);
}

static void t_the_echo_of_an_applied_change_is_not_a_change_outside(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_PARTY, NULL, 6, 0);
    resv_core_t c = rvfx_core(1, 1, "booth-1", 6, 1290);
    rvfx_texts_t texts = {{"Mira Example", "+000 000 0101", "mira@example.com", NULL, NULL}};
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    CHECK_EQ_U64(t, rvfx_apply(&g_st, 1), 1);
    c.updated_utc = RVFX_NOW + 5;
    CHECK_EQ_U64(t, rvfx_put_row(&g_st, &c, &texts), 1);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, 0);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->core.party, 6);
}

static void t_a_text_covered_by_a_waiting_change_is_not_a_change_outside(ctest_t *t) {
    resv_request_t r = rvfx_update(1, RESV_F_NOTES, NULL, 0, 0);
    resv_core_t c = rvfx_core(1, 1, "booth-1", 4, 1290);
    rvfx_texts_t texts = {{"Mira Example", "+000 000 0101", "mira@example.com", "Late arrival", NULL}};
    open_night();
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    CHECK_EQ_U64(t, rvfx_ask(&g_st, &r), 1);
    c.updated_utc = RVFX_NOW;
    CHECK_EQ_U64(t, rvfx_put_row(&g_st, &c, &texts), 1 + 1);
    CHECK_EQ_U64(t, rvfx_view(&g_st, 1)->outside_fields, 0);
    CHECK_EQ_U64(t, rvfx_text(&g_st, 1, RESV_TEXT_NOTES).len, 0);
}

CTEST_SUITE("resv_mirror",
    {"put_refuses_each_malformed_field", t_put_refuses_each_malformed_field},
    {"put_accepts_the_edges_of_the_mirror_ranges", t_put_accepts_the_edges_of_the_mirror_ranges},
    {"put_refuses_bad_tables_after_bad_fields", t_put_refuses_bad_tables_after_bad_fields},
    {"put_cancelled_checks_in_order_and_stores_once", t_put_cancelled_checks_in_order_and_stores_once},
    {"drop_refuses_a_zero_id_and_ignores_an_unknown_one", t_drop_refuses_a_zero_id_and_ignores_an_unknown_one},
    {"put_text_checks_in_order", t_put_text_checks_in_order},
    {"a_row_put_twice_appends_nothing_the_second_time", t_a_row_put_twice_appends_nothing_the_second_time},
    {"a_text_is_cleared_by_its_texts_bit", t_a_text_is_cleared_by_its_texts_bit},
    {"a_changed_third_part_is_the_only_part_emitted", t_a_changed_third_part_is_the_only_part_emitted},
    {"no_changed_outside_on_first_sight_or_for_a_new_records_texts",
     t_no_changed_outside_on_first_sight_or_for_a_new_records_texts},
    {"a_changed_text_alone_is_a_change_outside", t_a_changed_text_alone_is_a_change_outside},
    {"the_echo_of_an_applied_change_is_not_a_change_outside", t_the_echo_of_an_applied_change_is_not_a_change_outside},
    {"a_text_covered_by_a_waiting_change_is_not_a_change_outside",
     t_a_text_covered_by_a_waiting_change_is_not_a_change_outside})
