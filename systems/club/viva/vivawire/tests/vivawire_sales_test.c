#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

enum { INS_UTC = 1795903160, MARK_UTC = 1795946400 };

typedef struct {
    const char *key;
    const char *value;
} field_t;

enum { ROW_ID, ROW_INS, ROW_STATUS, ROW_TYPE, ROW_AMOUNT, ROW_TIP, ROW_COMMISSION, ROW_CURRENCY, ROW_TERMINAL, ROW_PARENT, ROW_FIELDS };

typedef struct {
    field_t fields[ROW_FIELDS];
    const char *extra;
} row_t;

static const uint8_t sale_id[CLUB_ID_BYTES] = {0x1f, 0x0e, 0x2d, 0x3c, 0x4b, 0x5a, 0x49, 0x68,
                                               0x87, 0x78, 0xa6, 0xb5, 0xc4, 0xd3, 0xe2, 0xf1};

static row_t good_row(void) {
    row_t row = {{{"TransactionId", "'1f0e2d3c-4b5a-4968-8778-a6b5c4d3e2f1'"},
                  {"InsDate", "'2026-11-28T23:59:20.117+02:00'"},
                  {"StatusId", "'F'"},
                  {"TransactionType", "{'TransactionTypeId':5,'Name':'CardCharge'}"},
                  {"Amount", "3.0"},
                  {"TipAmount", "0.0"},
                  {"Commission", "0.03"},
                  {"CurrencyCode", "'978'"},
                  {"SourceTerminalId", "16000001"},
                  {"ParentId", "null"}},
                 NULL};
    return row;
}

static row_t row_with(int field, const char *value) {
    row_t row = good_row();
    row.fields[field].value = value;
    return row;
}

static void add_row(const row_t *row, bool first) {
    bool first_field = true;
    size_t index;
    vivafx_text_add(first ? "{" : ",{");
    for (index = 0; index < ROW_FIELDS; index++) {
        if (row->fields[index].value == NULL) continue;
        vivafx_text_add(first_field ? "'" : ",'");
        vivafx_text_add(row->fields[index].key);
        vivafx_text_add("':");
        vivafx_text_add(row->fields[index].value);
        first_field = false;
    }
    if (row->extra != NULL) vivafx_text_add(row->extra);
    vivafx_text_add("}");
}

static vivafx_parsed_t parse_rows(viva_session_t *session, const viva_arg_t *arg, const row_t *rows, size_t count) {
    size_t index;
    vivafx_text_reset();
    vivafx_text_add("{'Transactions':[");
    for (index = 0; index < count; index++) add_row(&rows[index], index == 0);
    vivafx_text_add("],'ErrorCode':0,'ErrorText':null,'Success':true}");
    return vivafx_parse_body(session, VIVA_OP_SALES, arg, 200, vivafx_text());
}

static void window_session(viva_session_t *session) {
    memset(session, 0, sizeof *session);
    session->sent = VIVA_SENT_OP;
    session->window_from_utc = VIVAFX_WINTER_FROM;
    session->window_to_utc = VIVAFX_WINTER_TO;
}

static viva_arg_t window_arg(void) {
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    arg.from_utc = VIVAFX_WINTER_FROM;
    arg.to_utc = VIVAFX_WINTER_TO;
    return arg;
}

static cardpay_sale_t sale_at(size_t index) {
    cardpay_sale_t sale;
    memset(&sale, 0xEE, sizeof sale);
    if (!vivafx_payload(index, CARDPAY_PUT_SALE, &sale, sizeof sale)) memset(&sale, 0xEE, sizeof sale);
    return sale;
}

static void t_a_card_charge_becomes_a_put_sale(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    row_t row = good_row();
    vivafx_parsed_t parsed;
    cardpay_sale_t sale;
    window_session(&session);
    parsed = parse_rows(&session, &arg, &row, 1);
    sale = sale_at(0);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_MEM(t, sale.sale_id, sizeof sale.sale_id, sale_id, sizeof sale_id);
    CHECK_EQ_I64(t, sale.ins_utc, INS_UTC);
    CHECK_EQ_I64(t, sale.night, eutime_night(INS_UTC, CLUB_UTC_OFFSET_S));
    CHECK_EQ_I64(t, sale.night, 20785);
    CHECK_EQ_I64(t, sale.amount_cents, 300);
    CHECK_EQ_I64(t, sale.tip_cents, 0);
    CHECK_EQ_I64(t, sale.commission_cents, 3);
    CHECK_EQ_U64(t, sale.terminal, 16000001);
    CHECK_EQ_U64(t, sale.status, CARDPAY_STATUS_FINISHED);
    CHECK_EQ_U64(t, sale.type, 5);
    CHECK_EQ_U64(t, sale.flags, CARDPAY_FLAG_TILL);
    CHECK_EQ_U64(t, sale.reserved, 0);
    CHECK_EQ_I64(t, parsed.done.newest_utc, INS_UTC);
    CHECK_EQ_U64(t, parsed.done.rows, 1);
    CHECK_EQ_U64(t, parsed.done.put, 1);
    CHECK_EQ_U64(t, parsed.done.skipped, 0);
    CHECK_EQ_I64(t, parsed.done.from_utc, VIVAFX_WINTER_FROM);
    CHECK_EQ_I64(t, parsed.done.to_utc, VIVAFX_WINTER_TO);
    CHECK_EQ_U64(t, parsed.done.flags, 0);
}

static void t_every_status_letter_is_mapped(ctest_t *t) {
    static const char *const letters[] = {"'F'", "'E'", "'A'", "'R'", "'X'", "'M'", "'MA'", "'Q'"};
    static const uint8_t codes[] = {1, 2, 3, 4, 5, 6, 6, 7};
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    static row_t rows[8];
    size_t index;
    window_session(&session);
    for (index = 0; index < 8; index++) rows[index] = row_with(ROW_STATUS, letters[index]);
    CHECK_EQ_U64(t, parse_rows(&session, &arg, rows, 8).commands, 8);
    for (index = 0; index < 8; index++) CHECK_EQ_U64(t, sale_at(index).status, codes[index]);
}

static void t_tips_null_tips_and_numbers_as_strings_are_read(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    static row_t rows[3];
    window_session(&session);
    rows[0] = row_with(ROW_AMOUNT, "8.8");
    rows[1] = row_with(ROW_TIP, "null");
    rows[2] = row_with(ROW_AMOUNT, "'12.50'");
    rows[0].fields[ROW_TIP].value = "0.8";
    rows[1].fields[ROW_COMMISSION].value = "null";
    rows[2].fields[ROW_TYPE].value = "{'TransactionTypeId':'5'}";
    rows[2].fields[ROW_TERMINAL].value = "'16000001'";
    rows[2].fields[ROW_CURRENCY].value = "978";
    CHECK_EQ_U64(t, parse_rows(&session, &arg, rows, 3).commands, 3);
    CHECK_EQ_I64(t, sale_at(0).amount_cents, 880);
    CHECK_EQ_I64(t, sale_at(0).tip_cents, 80);
    CHECK_EQ_I64(t, sale_at(1).tip_cents, 0);
    CHECK_EQ_I64(t, sale_at(1).commission_cents, 0);
    CHECK_EQ_I64(t, sale_at(2).amount_cents, 1250);
    CHECK_EQ_U64(t, sale_at(2).type, 5);
    CHECK_EQ_U64(t, sale_at(2).terminal, 16000001);
}

static void t_a_refund_with_a_parent_carries_the_parent_flag(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    row_t row = row_with(ROW_PARENT, "'0a0b0c0d-0e0f-4011-8213-141516171819'");
    cardpay_sale_t sale;
    window_session(&session);
    row.fields[ROW_AMOUNT].value = "-3.0";
    row.fields[ROW_STATUS].value = "'F'";
    row.fields[ROW_TYPE].value = "{'TransactionTypeId':7}";
    CHECK_EQ_U64(t, parse_rows(&session, &arg, &row, 1).commands, 1);
    sale = sale_at(0);
    CHECK_EQ_I64(t, sale.amount_cents, -300);
    CHECK_EQ_U64(t, sale.type, 7);
    CHECK_EQ_U64(t, sale.flags, CARDPAY_FLAG_TILL | CARDPAY_FLAG_HAS_PARENT);
}

static void t_another_currency_is_skipped_and_counted(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    static row_t rows[2];
    vivafx_parsed_t parsed;
    window_session(&session);
    rows[0] = row_with(ROW_CURRENCY, "'975'");
    rows[1] = good_row();
    parsed = parse_rows(&session, &arg, rows, 2);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_U64(t, parsed.done.rows, 2);
    CHECK_EQ_U64(t, parsed.done.put, 1);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
}

static void t_invalid_rows_are_skipped_and_counted(ctest_t *t) {
    static const struct {
        int field;
        const char *value;
    } bad[] = {{ROW_ID, NULL},
               {ROW_ID, "'not-a-uuid'"},
               {ROW_ID, "'00000000-0000-0000-0000-000000000000'"},
               {ROW_INS, NULL},
               {ROW_INS, "'2026-11-28T23:59:20'"},
               {ROW_STATUS, NULL},
               {ROW_STATUS, "''"},
               {ROW_TYPE, NULL},
               {ROW_TYPE, "{'TransactionTypeId':256}"},
               {ROW_TYPE, "{'Name':'CardCharge'}"},
               {ROW_AMOUNT, NULL},
               {ROW_AMOUNT, "100000.01"},
               {ROW_AMOUNT, "1e2"},
               {ROW_TIP, "-0.5"},
               {ROW_TIP, "3.01"},
               {ROW_COMMISSION, "-0.01"},
               {ROW_COMMISSION, "100000.01"},
               {ROW_TERMINAL, "4294967296"},
               {ROW_TERMINAL, "-1"},
               {ROW_PARENT, "'x'"},
               {ROW_CURRENCY, NULL}};
    enum { BAD = sizeof bad / sizeof bad[0] };
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    static row_t rows[BAD + 2];
    vivafx_parsed_t parsed;
    size_t index;
    window_session(&session);
    for (index = 0; index < BAD; index++) rows[index] = row_with(bad[index].field, bad[index].value);
    rows[BAD] = good_row();
    rows[BAD].extra = ",'StatusId':'F'";
    rows[BAD + 1] = good_row();
    parsed = parse_rows(&session, &arg, rows, BAD + 2);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_U64(t, parsed.done.rows, BAD + 2);
    CHECK_EQ_U64(t, parsed.done.skipped, BAD + 1);
    CHECK_EQ_U64(t, parsed.done.put, 1);
}

static void t_a_row_that_is_not_an_object_is_skipped(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    vivafx_parsed_t parsed;
    window_session(&session);
    parsed = vivafx_parse(&session, VIVA_OP_SALES, &arg, "{'Success':true,'Transactions':[1,'x',null,[]]}");
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.done.rows, 4);
    CHECK_EQ_U64(t, parsed.done.skipped, 4);
    CHECK_EQ_U64(t, parsed.commands, 0);
}

static uint8_t flags_at(size_t index) {
    return sale_at(index).flags;
}

static void t_the_till_flag_follows_the_terminal_list(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    static row_t rows[3];
    window_session(&session);
    rows[0] = good_row();
    rows[1] = row_with(ROW_TERMINAL, "16000099");
    rows[2] = row_with(ROW_TERMINAL, "null");
    CHECK_EQ_U64(t, parse_rows(&session, &arg, rows, 3).commands, 3);
    CHECK_EQ_U64(t, flags_at(1), CARDPAY_FLAG_TILL);
    CHECK_EQ_U64(t, flags_at(2), CARDPAY_FLAG_TILL);
    CHECK_EQ_U64(t, sale_at(2).terminal, 0);
    session.n_terminals = 2;
    session.terminals[0] = 16000002;
    session.terminals[1] = 16000001;
    CHECK_EQ_U64(t, parse_rows(&session, &arg, rows, 3).commands, 3);
    CHECK_EQ_U64(t, flags_at(0), CARDPAY_FLAG_TILL);
    CHECK_EQ_U64(t, flags_at(1), 0);
    CHECK_EQ_U64(t, flags_at(2), 0);
}

static int64_t mark_at(size_t index) {
    cardpay_taken_up_to_t mark = {-1};
    if (!vivafx_payload(index, CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark)) return -1;
    return mark.up_to_utc;
}

static void t_the_configured_start_comes_first_and_the_pass_mark_last(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    static row_t rows[2];
    vivafx_parsed_t parsed;
    window_session(&session);
    rows[0] = good_row();
    rows[1] = row_with(ROW_ID, "'bad'");
    arg.flags = VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW;
    arg.mark_utc = MARK_UTC;
    parsed = parse_rows(&session, &arg, rows, 2);
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK_EQ_I64(t, mark_at(0), VIVAFX_WINTER_FROM);
    CHECK_EQ_U64(t, vivafx_type_at(1), CARDPAY_PUT_SALE);
    CHECK_EQ_I64(t, mark_at(2), MARK_UTC);
    CHECK_EQ_U64(t, parsed.done.flags, VIVA_DONE_STARTED_FROM_CONFIG | VIVA_DONE_MARKED);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.put, 1);
}

static void t_no_mark_without_the_last_window_flag_or_a_mark(ctest_t *t) {
    static viva_session_t session;
    viva_arg_t arg = window_arg();
    row_t row = good_row();
    vivafx_parsed_t parsed;
    window_session(&session);
    arg.mark_utc = MARK_UTC;
    arg.flags = VIVA_ARG_FIRST_WINDOW;
    parsed = parse_rows(&session, &arg, &row, 1);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_U64(t, parsed.done.flags, 0);
    arg.flags = VIVA_ARG_LAST_WINDOW;
    arg.mark_utc = 0;
    parsed = parse_rows(&session, &arg, &row, 1);
    CHECK_EQ_U64(t, parsed.commands, 1);
    arg.mark_utc = MARK_UTC;
    parsed = parse_rows(&session, &arg, NULL, 0);
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_I64(t, mark_at(0), MARK_UTC);
    CHECK_EQ_U64(t, parsed.done.flags, VIVA_DONE_MARKED);
}

CTEST_SUITE("vivawire_sales", {"a_card_charge_becomes_a_put_sale", t_a_card_charge_becomes_a_put_sale},
            {"every_status_letter_is_mapped", t_every_status_letter_is_mapped},
            {"tips_null_tips_and_numbers_as_strings_are_read", t_tips_null_tips_and_numbers_as_strings_are_read},
            {"a_refund_with_a_parent_carries_the_parent_flag", t_a_refund_with_a_parent_carries_the_parent_flag},
            {"another_currency_is_skipped_and_counted", t_another_currency_is_skipped_and_counted},
            {"invalid_rows_are_skipped_and_counted", t_invalid_rows_are_skipped_and_counted},
            {"a_row_that_is_not_an_object_is_skipped", t_a_row_that_is_not_an_object_is_skipped},
            {"the_till_flag_follows_the_terminal_list", t_the_till_flag_follows_the_terminal_list},
            {"the_configured_start_comes_first_and_the_pass_mark_last",
             t_the_configured_start_comes_first_and_the_pass_mark_last},
            {"no_mark_without_the_last_window_flag_or_a_mark", t_no_mark_without_the_last_window_flag_or_a_mark})
