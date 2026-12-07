#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv/tests/resv_bench.h"

static resv_book before;

static uint8_t refusal(uint16_t kind, const void *payload, uint32_t length) {
    if (bench_send(kind, payload, length) == 0) return 0;
    return resv_bench_reason(0) == BENCH_NO_OUTPUT ? 0 : resv_bench_reason(0);
}

static uint8_t put_refusal(const reservations_core *core) {
    if (resv_bench_put(core, NULL) == 0) return 0;
    return resv_bench_reason(0) == BENCH_NO_OUTPUT ? 0 : resv_bench_reason(0);
}

static reservations_core row(void) {
    return resv_bench_core(1, 1, "booth-1", 4);
}

enum { NO_ID, NO_EVENT, BAD_STATUS, NO_PARTY, LATE, BAD_LANG, BAD_TEXTS, NO_TIME, UPDATED_FIRST, KINDS };

static reservations_core broken_row(int kind) {
    reservations_core core = row();
    if (kind == NO_ID) memset(core.reservation, 0, 16);
    if (kind == NO_EVENT) memset(core.event, 0, 16);
    if (kind == BAD_STATUS) core.status = RESV_NOT_BOOKED;
    if (kind == NO_PARTY) core.party = 0;
    if (kind == LATE) core.arrival_min = RESERVATIONS_ARRIVAL_MIRROR_MAX + 1;
    if (kind == BAD_LANG) core.lang[1] = '1';
    if (kind == BAD_TEXTS) core.texts = 32;
    if (kind == NO_TIME) core.created_utc = core.updated_utc = 0;
    if (kind == UPDATED_FIRST) core.updated_utc = core.created_utc - 1;
    return core;
}

static void t_put_refuses_each_malformed_field(ctest_t *test) {
    reservations_core core = row();
    CHECK(test, resv_bench_open());
    for (int kind = NO_ID; kind < KINDS; kind++) {
        reservations_core broken = broken_row(kind);
        CHECK_EQ_U64(test, put_refusal(&broken), RESERVATIONS_REJECT_BAD_FIELD);
    }
    core.reserved_core = 1;
    CHECK_EQ_I64(test, resv_bench_step_at(RESERVATIONS_PUT, &core, sizeof core, bench_time_us(BENCH_NOW)), EVTEST_INVALID);
    CHECK_EQ_U64(test, resv_bench_book()->n_rejected, KINDS);
    CHECK_EQ_U64(test, resv_bench_book()->n_records, 0);
}

static void t_put_accepts_the_edges_of_the_mirror_ranges(ctest_t *test) {
    reservations_core core = row();
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, resv_bench_open());
    core.party = 255;
    core.arrival_min = RESERVATIONS_ARRIVAL_MIRROR_MAX;
    core.lang[0] = 0;
    core.lang[1] = 0;
    memcpy(core.table, "abcdefghijklmnop", 16);
    CHECK_EQ_U64(test, put_refusal(&core), 0);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_SET);
    CHECK(test, evtest_output(&resv_bench_kit()->bench, 0, &head, &payload));
    CHECK_EQ_I64(test, head.time_us, bench_time_us(BENCH_NOW));
    CHECK_EQ_U64(test, head.cause + 1, head.seq);
}

static void t_put_refuses_bad_tables_after_bad_fields(ctest_t *test) {
    reservations_core core = row();
    CHECK(test, resv_bench_open());
    memset(core.table, 0, 16);
    CHECK_EQ_U64(test, put_refusal(&core), RESERVATIONS_REJECT_BAD_TABLE);
    core.table[0] = (char)0xFF;
    CHECK_EQ_U64(test, put_refusal(&core), RESERVATIONS_REJECT_BAD_TABLE);
    memcpy(core.table, "b1\0x", 4);
    CHECK_EQ_U64(test, put_refusal(&core), RESERVATIONS_REJECT_BAD_TABLE);
    core.party = 0;
    CHECK_EQ_U64(test, put_refusal(&core), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, resv_bench_rejected(0).command, RESERVATIONS_COMMAND_PUT);
    CHECK(test, memcmp(resv_bench_rejected(0).reservation, core.reservation, 16) == 0);
}

static void t_put_cancelled_checks_in_order_and_stores_once(ctest_t *test) {
    reservations_core core = row();
    reservations_cancelled cancelled = {{0}, BENCH_NOW};
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, refusal(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled), RESERVATIONS_REJECT_BAD_FIELD);
    bench_id(cancelled.reservation, 1);
    cancelled.cancelled_utc = 0;
    CHECK_EQ_U64(test, refusal(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled), RESERVATIONS_REJECT_BAD_FIELD);
    cancelled.cancelled_utc = BENCH_NOW;
    CHECK_EQ_U64(test, refusal(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled), RESERVATIONS_REJECT_UNKNOWN);
    (void)resv_bench_put(&core, NULL);
    CHECK_EQ_U64(test, refusal(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled),
                 RESERVATIONS_REJECT_NOT_CANCELLED);
    CHECK_EQ_U64(test, resv_bench_rejected(0).command, RESERVATIONS_COMMAND_PUT_CANCELLED);
    core.status = RESERVATIONS_STATUS_CANCELLED;
    (void)resv_bench_put(&core, NULL);
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_CANCELLED_AT);
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled), 0);
    CHECK_EQ_I64(test, resv_bench_view(1)->cancelled_utc, BENCH_NOW);
}

static void t_drop_refuses_a_zero_id_and_ignores_an_unknown_one(ctest_t *test) {
    reservations_removal drop;
    CHECK(test, resv_bench_open());
    memset(&drop, 0, sizeof drop);
    CHECK_EQ_U64(test, refusal(RESERVATIONS_DROP, &drop, sizeof drop), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, resv_bench_rejected(0).command, RESERVATIONS_COMMAND_DROP);
    bench_id(drop.reservation, 1);
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_DROP, &drop, sizeof drop), 0);
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_DROP, &drop, sizeof drop), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_REMOVED);
    CHECK_EQ_U64(test, bench_send(RESERVATIONS_DROP, &drop, sizeof drop), 0);
    CHECK_EQ_U64(test, resv_bench_book()->used, 0);
}

static void t_put_text_checks_in_order(ctest_t *test) {
    reservations_core core = row();
    bench_texts texts = {{"Mira Example", "+000 000 0101", NULL, "\xC3\x28", NULL}};
    CHECK(test, resv_bench_open());
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_NOTES;
    CHECK_EQ_U64(test, resv_bench_put(&core, &texts), 3);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_SET);
    CHECK_EQ_U64(test, resv_bench_reason(1), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, resv_bench_rejected(1).field, RESERVATIONS_FIELD_PHONE);
    CHECK_EQ_U64(test, resv_bench_rejected(1).command, RESERVATIONS_COMMAND_PUT_TEXT);
    CHECK_EQ_U64(test, resv_bench_rejected(2).field, RESERVATIONS_FIELD_NOTES);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NAME), "Mira Example"));
    texts.text[0] = resv_bench_fill(129, 'm');
    texts.text[1] = NULL;
    texts.text[3] = NULL;
    CHECK_EQ_U64(test, resv_bench_put(&core, &texts), 1);
    CHECK_EQ_U64(test, resv_bench_reason(0), RESERVATIONS_REJECT_BAD_TEXT);
    CHECK_EQ_U64(test, resv_bench_rejected(0).field, RESERVATIONS_FIELD_NAME);
    texts.text[0] = resv_bench_fill(128, 'm');
    CHECK_EQ_U64(test, resv_bench_put(&core, &texts), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_TEXT_SET);
}

static reservations_core full_row(void) {
    reservations_core core = row();
    core.status = RESERVATIONS_STATUS_CANCELLED;
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_PHONE | RESERVATIONS_TEXT_BIT_REASON;
    return core;
}

static uint32_t pull_full_row(void) {
    reservations_core core = full_row();
    reservations_cancelled cancelled = {{0}, BENCH_NOW - 600};
    bench_texts texts = {{"Mira Example", "+000 000 0101", NULL, NULL, "Guest called to cancel"}};
    uint32_t facts = resv_bench_put(&core, &texts);
    bench_id(cancelled.reservation, 1);
    return facts + bench_send(RESERVATIONS_PUT_CANCELLED, &cancelled, sizeof cancelled);
}

static void t_a_row_put_twice_appends_nothing_the_second_time(ctest_t *test) {
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, pull_full_row(), 1 + 1);
    memcpy(&before, resv_bench_book(), sizeof before);
    CHECK_EQ_U64(test, pull_full_row(), 0);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
}

static void t_unchanged_put_emits_nothing(ctest_t *test) {
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 1);
    memcpy(&before, resv_bench_book(), sizeof before);
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 0);
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, resv_bench_book()->n_refused, 0);
}

static void t_a_text_is_cleared_by_its_texts_bit(ctest_t *test) {
    reservations_core core = full_row();
    CHECK(test, resv_bench_open());
    (void)pull_full_row();
    core.texts = RESERVATIONS_TEXT_BIT_NAME | RESERVATIONS_TEXT_BIT_REASON;
    core.updated_utc++;
    CHECK_EQ_U64(test, resv_bench_put(&core, NULL), 2);
    CHECK_EQ_U64(test, bench_text(1, RESERVATIONS_FIELD_PHONE).len, 0);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NAME), "Mira Example"));
    CHECK_EQ_U64(test, resv_bench_book()->used, RESV_BLOB_HEADER + 12 + 22);
}

static void t_a_changed_third_part_is_the_only_part_emitted(ctest_t *test) {
    char notes[157];
    reservations_core core = row();
    bench_texts texts = {{NULL, NULL, NULL, notes, NULL}};
    CHECK(test, resv_bench_open());
    memset(notes, 'a', 156);
    notes[156] = '\0';
    core.texts = RESERVATIONS_TEXT_BIT_NOTES;
    CHECK_EQ_U64(test, resv_bench_put(&core, &texts), 1);
    notes[150] = 'z';
    CHECK_EQ_U64(test, resv_bench_put(&core, &texts), 1);
    CHECK_EQ_U64(test, resv_bench_kind(0), RESERVATIONS_TEXT_SET);
    CHECK_EQ_U64(test, bench_output_bytes(0), RESERVATIONS_TEXT_SET_BYTES + 156);
    CHECK(test, bench_str_is(bench_text(1, RESERVATIONS_FIELD_NOTES), notes));
    CHECK_EQ_U64(test, resv_bench_book()->n_refused, 0);
}

static void t_no_changed_outside_on_first_sight_or_for_a_new_records_texts(ctest_t *test) {
    CHECK(test, resv_bench_open());
    CHECK_EQ_U64(test, bench_seed_row(1, 1, "booth-1"), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, 0);
    CHECK_EQ_I64(test, resv_bench_view(1)->outside_utc, 0);
}

static void t_a_changed_text_alone_is_a_change_outside(ctest_t *test) {
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    bench_texts texts = {{"Mira Example", "+000 000 0202", "mira@example.com", NULL, NULL}};
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    core.updated_utc = BENCH_NOW;
    CHECK_EQ_U64(test, bench_put_row(&core, &texts), 1 + 1);
    CHECK_EQ_U64(test, bench_outside(1).fields, RESERVATIONS_CHANGE_GUEST);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, RESERVATIONS_CHANGE_GUEST);
    CHECK_EQ_I64(test, resv_bench_view(1)->outside_utc, BENCH_NOW);
}

static void t_the_echo_of_an_applied_change_is_not_a_change_outside(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_PARTY, NULL, 6);
    reservations_core core = resv_bench_core(1, 1, "booth-1", 6);
    bench_texts texts = {{"Mira Example", "+000 000 0101", "mira@example.com", NULL, NULL}};
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    CHECK_EQ_U64(test, bench_apply(1), 1);
    core.updated_utc = BENCH_NOW + 5;
    CHECK_EQ_U64(test, bench_put_row(&core, &texts), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, 0);
    CHECK_EQ_U64(test, resv_bench_view(1)->core.party, 6);
}

static void t_a_text_covered_by_a_waiting_change_is_not_a_change_outside(ctest_t *test) {
    resv_request request = bench_update(1, RESERVATIONS_CHANGE_NOTES, NULL, 0);
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    bench_texts texts = {{"Mira Example", "+000 000 0101", "mira@example.com", "Late arrival", NULL}};
    CHECK(test, resv_bench_open());
    (void)bench_seed_row(1, 1, "booth-1");
    CHECK_EQ_U64(test, bench_ask(&request, NULL), 1);
    core.updated_utc = BENCH_NOW;
    CHECK_EQ_U64(test, bench_put_row(&core, &texts), 1);
    CHECK_EQ_U64(test, resv_bench_view(1)->outside_fields, 0);
    CHECK_EQ_U64(test, bench_text(1, RESERVATIONS_FIELD_NOTES).len, 0);
}

static void t_lengths_that_disagree_with_the_tail_change_nothing(ctest_t *test) {
    static _Alignas(8) unsigned char sent[sizeof(reservations_core) + 64];
    reservations_core core = resv_bench_core(1, 1, "booth-1", 4);
    uint32_t length = (uint32_t)sizeof core + 12u;
    CHECK(test, resv_bench_open());
    memcpy(&before, resv_bench_book(), sizeof before);
    core.texts = RESERVATIONS_TEXT_BIT_NAME;
    for (uint16_t name = 11; name <= 13; name += 2) {
        core.name_bytes = name;
        memcpy(sent, &core, sizeof core);
        memcpy(sent + sizeof core, "Mira Example", 12);
        CHECK(test, resv_bench_step_at(RESERVATIONS_PUT, sent, length, bench_time_us(BENCH_NOW)) != EVTEST_OK);
        CHECK(test, bench_fold_stored(RESERVATIONS_SET, sent, length) != EVTEST_OK);
    }
    CHECK_EQ_MEM(test, resv_bench_book(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("resv_mirror", {"lengths_that_disagree_with_the_tail_change_nothing", t_lengths_that_disagree_with_the_tail_change_nothing},
            {"put_refuses_each_malformed_field", t_put_refuses_each_malformed_field},
            {"put_accepts_the_edges_of_the_mirror_ranges", t_put_accepts_the_edges_of_the_mirror_ranges},
            {"put_refuses_bad_tables_after_bad_fields", t_put_refuses_bad_tables_after_bad_fields},
            {"put_cancelled_checks_in_order_and_stores_once", t_put_cancelled_checks_in_order_and_stores_once},
            {"drop_refuses_a_zero_id_and_ignores_an_unknown_one", t_drop_refuses_a_zero_id_and_ignores_an_unknown_one},
            {"put_text_checks_in_order", t_put_text_checks_in_order},
            {"a_row_put_twice_appends_nothing_the_second_time", t_a_row_put_twice_appends_nothing_the_second_time},
            {"unchanged_put_emits_nothing", t_unchanged_put_emits_nothing},
            {"a_text_is_cleared_by_its_texts_bit", t_a_text_is_cleared_by_its_texts_bit},
            {"a_changed_third_part_is_the_only_part_emitted", t_a_changed_third_part_is_the_only_part_emitted},
            {"no_changed_outside_on_first_sight_or_for_a_new_records_texts",
             t_no_changed_outside_on_first_sight_or_for_a_new_records_texts},
            {"a_changed_text_alone_is_a_change_outside", t_a_changed_text_alone_is_a_change_outside},
            {"the_echo_of_an_applied_change_is_not_a_change_outside",
             t_the_echo_of_an_applied_change_is_not_a_change_outside},
            {"a_text_covered_by_a_waiting_change_is_not_a_change_outside",
             t_a_text_covered_by_a_waiting_change_is_not_a_change_outside})
