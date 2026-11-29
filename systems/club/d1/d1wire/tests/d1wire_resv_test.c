#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { HTTP_OK = 200, ARRIVAL_DEFAULT = 1290, CREATED_UTC = 1796119200, UPDATED_UTC = 1796119500 };

static const char prefix[] = "2b7e1516-28ae-4d2a-9f15-00000000";
static const char resv_a_json[] = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"";

static d1fx_row_t g_rows[D1_RESV_PAGE];

static bool ready(void) {
    d1fx_reset();
    if (!d1fx_prepare()) return false;
    d1fx_forget_commands();
    return true;
}

static club_net_outcome_t parse_all(core_str_t body, d1_done_page_t *done) {
    uint8_t raw[CLUB_NET_DONE_ARG_BYTES];
    d1_arg_page_t arg;
    club_net_wanted_t wanted;
    club_net_outcome_t outcome;
    memset(&arg, 0, sizeof arg);
    arg.flags = D1_PAGE_GAPS_OK;
    wanted = d1fx_wanted(D1_OP_RESV_ALL, &arg, sizeof arg);
    outcome = d1fx_parse(&wanted, HTTP_OK, body, raw);
    memcpy(done, raw, sizeof *done);
    return outcome;
}

static resv_core_t default_core(void) {
    resv_core_t core;
    memset(&core, 0, sizeof core);
    d1fx_id(d1fx_resv_a, core.id);
    d1fx_id(d1fx_event_a, core.event);
    memcpy(core.table, "B3", 2);
    core.created_utc = CREATED_UTC;
    core.updated_utc = UPDATED_UTC;
    core.arrival_min = ARRIVAL_DEFAULT;
    core.party = 4;
    core.status = RESV_ACTIVE;
    memcpy(core.lang, "bg", 2);
    core.texts = RESV_T_NAME | RESV_T_PHONE | RESV_T_EMAIL | RESV_T_NOTES;
    return core;
}

static textparts_part_t part_of(const char *text, uint8_t field, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    (void)textparts_make(d1fx_str(text), part, &made);
    d1fx_id(d1fx_resv_a, made.owner);
    made.field = field;
    return made;
}

static const resv_core_t *first_put(void) {
    for (size_t pos = 0; pos < d1fx_n_commands(); pos++) {
        if (d1fx_command_at(pos)->h.type == RESV_PUT) return (const resv_core_t *)d1fx_command_at(pos)->p.b;
    }
    return NULL;
}

static void t_a_row_puts_the_record_then_each_text_in_field_order(ctest_t *t) {
    d1_done_page_t done;
    static resv_core_t core;
    static textparts_part_t name, phone, email, notes;
    core = default_core();
    name = part_of("Мила Примерова", RESV_TEXT_NAME, 0);
    phone = part_of("+000 000 000 001", RESV_TEXT_PHONE, 0);
    email = part_of("mila@example.com", RESV_TEXT_EMAIL, 0);
    notes = part_of("Близо до сцената", RESV_TEXT_NOTES, 0);
    CHECK(t, ready());
    g_rows[0] = d1fx_resv_row(resv_a_json);
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_n_commands(), 5);
    CHECK(t, d1fx_command_is(0, RESV_PUT, &core, sizeof core));
    CHECK(t, d1fx_command_is(1, RESV_PUT_TEXT, &name, sizeof name));
    CHECK(t, d1fx_command_is(2, RESV_PUT_TEXT, &phone, sizeof phone));
    CHECK(t, d1fx_command_is(3, RESV_PUT_TEXT, &email, sizeof email));
    CHECK(t, d1fx_command_is(4, RESV_PUT_TEXT, &notes, sizeof notes));
    CHECK_EQ_U64(t, done.rows, 1);
    CHECK_EQ_U64(t, done.verdict, D1_DONE_ROWS);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, 1);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_the_same_row_twice_changes_nothing_the_second_time(ctest_t *t) {
    d1_done_page_t done;
    resv_slice_t *before;
    static resv_slice_t copy;
    CHECK(t, ready());
    g_rows[0] = d1fx_resv_row(resv_a_json);
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    before = d1fx_resv();
    copy = *before;
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_MEM(t, &copy, sizeof copy, d1fx_resv(), sizeof copy);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_an_update_before_the_creation_is_clamped_to_it(ctest_t *t) {
    d1_done_page_t done;
    CHECK(t, ready());
    g_rows[0] = d1fx_resv_row(resv_a_json);
    g_rows[0].value[D1FX_COL_UPDATED] = "\"2026-12-01T09:59:59.999+00:00\"";
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK(t, first_put() != NULL);
    CHECK_EQ_I64(t, first_put()->created_utc, CREATED_UTC);
    CHECK_EQ_I64(t, first_put()->updated_utc, CREATED_UTC);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_cancel_time_is_put_only_for_a_cancelled_row(ctest_t *t) {
    d1_done_page_t done;
    resv_cancelled_t cancelled;
    memset(&cancelled, 0, sizeof cancelled);
    d1fx_id(d1fx_resv_a, cancelled.id);
    cancelled.cancelled_utc = UPDATED_UTC;
    CHECK(t, ready());
    g_rows[0] = d1fx_resv_row(resv_a_json);
    g_rows[0].value[D1FX_COL_CANCELLED] = "\"2026-12-01T10:05:00.9Z\"";
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_PUT_CANCELLED), 0);
    g_rows[0].value[D1FX_COL_CANCELLED] = "\"not a time\"";
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.skipped, 0);
    g_rows[0].value[D1FX_COL_STATUS] = "\"cancelled\"";
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.skipped, 1);
    g_rows[0].value[D1FX_COL_CANCELLED] = "\"2026-12-01T10:05:00.9Z\"";
    d1fx_forget_commands();
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK(t, d1fx_command_is(1, RESV_PUT_CANCELLED, &cancelled, sizeof cancelled));
    g_rows[0].value[D1FX_COL_CANCELLED] = "null";
    d1fx_forget_commands();
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_PUT_CANCELLED), 0);
    CHECK_EQ_U64(t, done.skipped, 0);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_language_that_is_not_two_letters_reads_as_none(ctest_t *t) {
    const char *langs[4] = {"\"EN\"", "\"bul\"", "null", "7"};
    d1_done_page_t done;
    for (size_t pos = 0; pos < 4; pos++) {
        CHECK(t, ready());
        g_rows[0] = d1fx_resv_row(resv_a_json);
        g_rows[0].value[D1FX_COL_LANG] = langs[pos];
        CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
        CHECK(t, first_put() != NULL);
        CHECK_EQ_MEM(t, first_put()->lang, 2, "\0\0", 2);
    }
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_long_texts_are_cut_on_a_character_boundary_at_their_limits(ctest_t *t) {
    d1_done_page_t done;
    CHECK(t, ready());
    g_rows[0] = d1fx_resv_row(resv_a_json);
    g_rows[0].value[D1FX_COL_NAME] = d1fx_quoted(d1fx_repeat("€", 43));
    g_rows[0].value[D1FX_COL_PHONE] = d1fx_quoted(d1fx_repeat("+000 000 ", 4));
    g_rows[0].value[D1FX_COL_NOTES] = d1fx_quoted(d1fx_repeat("€", 342));
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK(t, resv_view_text(d1fx_resv(), d1fx_texts(), first_put()->id, RESV_TEXT_NAME).len == 126);
    CHECK(t, resv_view_text(d1fx_resv(), d1fx_texts(), first_put()->id, RESV_TEXT_PHONE).len == 32);
    CHECK(t, resv_view_text(d1fx_resv(), d1fx_texts(), first_put()->id, RESV_TEXT_NOTES).len == 1023);
    CHECK_EQ_U64(t, d1fx_count_type(RESV_PUT_TEXT), 3 + 1 + 1 + 21);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_three_part_note_is_sent_whole_from_part_zero(ctest_t *t) {
    d1_done_page_t done;
    const char *note;
    textparts_part_t parts[3];
    CHECK(t, ready());
    note = d1fx_repeat("Маса до прозореца, моля. ", 3);
    g_rows[0] = d1fx_resv_row(resv_a_json);
    g_rows[0].value[D1FX_COL_NOTES] = d1fx_quoted(note);
    for (size_t pos = 0; pos < 3; pos++) parts[pos] = part_of(note, RESV_TEXT_NOTES, pos);
    CHECK_EQ_U64(t, textparts_count(d1fx_str(note)), 3);
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, 1), &done), CLUB_NET_OK);
    CHECK(t, d1fx_command_is(4, RESV_PUT_TEXT, &parts[0], sizeof parts[0]));
    CHECK(t, d1fx_command_is(5, RESV_PUT_TEXT, &parts[1], sizeof parts[1]));
    CHECK(t, d1fx_command_is(6, RESV_PUT_TEXT, &parts[2], sizeof parts[2]));
    CHECK(t, core_str_eq(resv_view_text(d1fx_resv(), d1fx_texts(), first_put()->id, RESV_TEXT_NOTES), d1fx_str(note)));
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

static void t_a_page_at_its_row_limit_with_the_longest_values_continues(ctest_t *t) {
    d1_done_page_t done;
    uint8_t last[16];
    CHECK(t, ready());
    for (size_t pos = 0; pos < D1_RESV_PAGE; pos++) {
        g_rows[pos] = d1fx_resv_row(d1fx_quoted(d1fx_numbered_id(prefix, pos + 1)));
        g_rows[pos].value[D1FX_COL_NAME] = d1fx_quoted(d1fx_repeat("Ж", 128));
        g_rows[pos].value[D1FX_COL_EMAIL] = d1fx_quoted(d1fx_repeat("e", 128));
        g_rows[pos].value[D1FX_COL_NOTES] = d1fx_quoted(d1fx_repeat("\\u00e9", 1024));
        g_rows[pos].value[D1FX_COL_REASON] = d1fx_quoted(d1fx_repeat("Я", 128));
        g_rows[pos].value[D1FX_COL_TBL] = "\"Тераса-12\"";
    }
    d1fx_id(d1fx_numbered_id(prefix, D1_RESV_PAGE), last);
    CHECK_EQ_I64(t, parse_all(d1fx_answer(g_rows, D1_RESV_PAGE), &done), CLUB_NET_OK);
    CHECK_EQ_U64(t, done.rows, D1_RESV_PAGE);
    CHECK_EQ_U64(t, done.skipped, 0);
    CHECK_EQ_MEM(t, done.last_row, 16, last, 16);
    CHECK_EQ_U64(t, d1fx_resv()->n_records, D1_RESV_PAGE);
    CHECK_EQ_U64(t, d1fx_rejections(), 0);
}

CTEST_SUITE("d1wire_resv",
            {"a_row_puts_the_record_then_each_text_in_field_order",
             t_a_row_puts_the_record_then_each_text_in_field_order},
            {"the_same_row_twice_changes_nothing_the_second_time", t_the_same_row_twice_changes_nothing_the_second_time},
            {"an_update_before_the_creation_is_clamped_to_it", t_an_update_before_the_creation_is_clamped_to_it},
            {"a_cancel_time_is_put_only_for_a_cancelled_row", t_a_cancel_time_is_put_only_for_a_cancelled_row},
            {"a_language_that_is_not_two_letters_reads_as_none", t_a_language_that_is_not_two_letters_reads_as_none},
            {"long_texts_are_cut_on_a_character_boundary_at_their_limits",
             t_long_texts_are_cut_on_a_character_boundary_at_their_limits},
            {"a_three_part_note_is_sent_whole_from_part_zero", t_a_three_part_note_is_sent_whole_from_part_zero},
            {"a_page_at_its_row_limit_with_the_longest_values_continues",
             t_a_page_at_its_row_limit_with_the_longest_values_continues})
