#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { INS_UTC = 1795903160, MARK_UTC = 1795946400 };

typedef struct field {
    const char *key;
    const char *value;
} field;

enum { ROW_ID, ROW_INS, ROW_STATUS, ROW_TYPE, ROW_AMOUNT, ROW_TIP, ROW_COMMISSION, ROW_CURRENCY, ROW_TERMINAL, ROW_PARENT, ROW_FIELDS };

typedef struct sale_text {
    field fields[ROW_FIELDS];
    const char *extra;
} sale_text;

static const uint8_t sale_id[BANK_ID_BYTES] = {0x1f, 0x0e, 0x2d, 0x3c, 0x4b, 0x5a, 0x49, 0x68,
                                               0x87, 0x78, 0xa6, 0xb5, 0xc4, 0xd3, 0xe2, 0xf1};

static sale_text good_row(void) {
    sale_text row = {{{"TransactionId", "'1f0e2d3c-4b5a-4968-8778-a6b5c4d3e2f1'"},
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

static sale_text row_with(int which, const char *value) {
    sale_text row = good_row();
    row.fields[which].value = value;
    return row;
}

static void add_row(const sale_text *row, bool first) {
    bool first_field = true;
    fx_put(first ? "{" : ",{");
    for (size_t index = 0; index < ROW_FIELDS; index++) {
        if (row->fields[index].value == NULL) continue;
        fx_put(first_field ? "'" : ",'");
        fx_put(row->fields[index].key);
        fx_put("':");
        fx_put(row->fields[index].value);
        first_field = false;
    }
    if (row->extra != NULL) fx_put(row->extra);
    fx_put("}");
}

static bench_parsed parse_rows(const viva_arg *arg, const sale_text *rows, size_t count) {
    viva_parse_fx_reset();
    fx_sales_open();
    for (size_t index = 0; index < count; index++) add_row(&rows[index], index == 0);
    fx_sales_close();
    return bench_parse(VIVA_OP_SALES, arg, 200, fx_doc());
}

static bank_cardpay_sale sale_at(uint32_t nth) {
    bank_cardpay_sale sale;
    if (!bench_take(OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE, nth, &sale, sizeof sale)) memset(&sale, 0xEE, sizeof sale);
    return sale;
}

static void t_a_card_charge_becomes_a_put_sale(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    sale_text row = good_row();
    bench_parsed parsed;
    bank_cardpay_sale sale;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_rows(&arg, &row, 1);
    sale = sale_at(0);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_MEM(test, sale.sale_id, sizeof sale.sale_id, sale_id, sizeof sale_id);
    CHECK_EQ_I64(test, sale.ins_utc, INS_UTC);
    CHECK_EQ_I64(test, sale.night, eutime_night(INS_UTC, VIVA_PARSE_UTC_OFFSET_S));
    CHECK_EQ_I64(test, sale.night, 20785);
    CHECK_EQ_I64(test, sale.amount_cents, 300);
    CHECK_EQ_I64(test, sale.tip_cents, 0);
    CHECK_EQ_I64(test, sale.commission_cents, 3);
    CHECK_EQ_U64(test, sale.terminal, 16000001);
    CHECK_EQ_U64(test, sale.status, BANK_SALE_FINISHED);
    CHECK_EQ_U64(test, sale.type, 5);
    CHECK_EQ_U64(test, sale.flags, BANK_SALE_TILL);
    CHECK_EQ_U64(test, sale.reserved, 0);
}

static void t_a_card_charge_counts_one_row_in_its_window(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    sale_text row = good_row();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_rows(&arg, &row, 1);
    CHECK_EQ_I64(test, parsed.done.newest_utc, INS_UTC);
    CHECK_EQ_U64(test, parsed.done.rows, 1);
    CHECK_EQ_U64(test, parsed.done.put, 1);
    CHECK_EQ_U64(test, parsed.done.skipped, 0);
    CHECK_EQ_I64(test, parsed.done.from_utc, BENCH_WINTER_FROM);
    CHECK_EQ_I64(test, parsed.done.to_utc, BENCH_WINTER_TO);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
}

static void t_every_status_letter_is_mapped(ctest_t *test) {
    static const char *const letters[] = {"'F'", "'E'", "'A'", "'R'", "'X'", "'M'", "'MA'", "'Q'"};
    static const uint8_t codes[] = {1, 2, 3, 4, 5, 6, 6, 7};
    static sale_text rows[8];
    viva_arg arg = bench_window_arg();
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < 8; index++) rows[index] = row_with(ROW_STATUS, letters[index]);
    CHECK_EQ_U64(test, parse_rows(&arg, rows, 8).commands, 8);
    for (uint32_t index = 0; index < 8; index++) CHECK_EQ_U64(test, sale_at(index).status, codes[index]);
}

static void check_the_three_tip_sales(ctest_t *test) {
    bank_cardpay_sale first = sale_at(0);
    bank_cardpay_sale second = sale_at(1);
    bank_cardpay_sale third = sale_at(2);
    CHECK_EQ_I64(test, first.amount_cents, 880);
    CHECK_EQ_I64(test, first.tip_cents, 80);
    CHECK_EQ_I64(test, second.tip_cents, 0);
    CHECK_EQ_I64(test, second.commission_cents, 0);
    CHECK_EQ_I64(test, third.amount_cents, 1250);
    CHECK_EQ_U64(test, third.type, 5);
    CHECK_EQ_U64(test, third.terminal, 16000001);
}

static void t_tips_null_tips_and_numbers_as_strings_are_read(ctest_t *test) {
    static sale_text rows[3];
    viva_arg arg = bench_window_arg();
    CHECK(test, viva_parse_bench_open());
    rows[0] = row_with(ROW_AMOUNT, "8.8");
    rows[1] = row_with(ROW_TIP, "null");
    rows[2] = row_with(ROW_AMOUNT, "'12.50'");
    rows[0].fields[ROW_TIP].value = "0.8";
    rows[1].fields[ROW_COMMISSION].value = "null";
    rows[2].fields[ROW_TYPE].value = "{'TransactionTypeId':'5'}";
    rows[2].fields[ROW_TERMINAL].value = "'16000001'";
    rows[2].fields[ROW_CURRENCY].value = "978";
    CHECK_EQ_U64(test, parse_rows(&arg, rows, 3).commands, 3);
    check_the_three_tip_sales(test);
}

static void t_a_refund_with_a_parent_carries_the_parent_flag(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    sale_text row = row_with(ROW_PARENT, "'0a0b0c0d-0e0f-4011-8213-141516171819'");
    bank_cardpay_sale sale;
    CHECK(test, viva_parse_bench_open());
    row.fields[ROW_AMOUNT].value = "-3.0";
    row.fields[ROW_TYPE].value = "{'TransactionTypeId':7}";
    CHECK_EQ_U64(test, parse_rows(&arg, &row, 1).commands, 1);
    sale = sale_at(0);
    CHECK_EQ_I64(test, sale.amount_cents, -300);
    CHECK_EQ_U64(test, sale.type, 7);
    CHECK_EQ_U64(test, sale.flags, BANK_SALE_TILL | BANK_SALE_HAS_PARENT);
}

static void t_another_currency_is_skipped_and_counted(ctest_t *test) {
    static sale_text rows[2];
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    rows[0] = row_with(ROW_CURRENCY, "'975'");
    rows[1] = good_row();
    parsed = parse_rows(&arg, rows, 2);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.done.rows, 2);
    CHECK_EQ_U64(test, parsed.done.put, 1);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
}

static const struct {
    int which;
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

static void t_invalid_rows_are_skipped_and_counted(ctest_t *test) {
    static sale_text rows[BAD + 2];
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < BAD; index++) rows[index] = row_with(bad[index].which, bad[index].value);
    rows[BAD] = good_row();
    rows[BAD].extra = ",'StatusId':'F'";
    rows[BAD + 1] = good_row();
    parsed = parse_rows(&arg, rows, BAD + 2);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.done.rows, BAD + 2);
    CHECK_EQ_U64(test, parsed.done.skipped, BAD + 1);
    CHECK_EQ_U64(test, parsed.done.put, 1);
}

static void t_a_row_that_is_not_an_object_is_skipped(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = bench_parse(VIVA_OP_SALES, &arg, 200, fx_json("{'Success':true,'Transactions':[1,'x',null,[]]}"));
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.rows, 4);
    CHECK_EQ_U64(test, parsed.done.skipped, 4);
    CHECK_EQ_U64(test, parsed.commands, 0);
}

static void t_an_empty_type_skips_only_its_row(ctest_t *test) {
    static sale_text rows[2];
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    rows[0] = row_with(ROW_TYPE, "{}");
    rows[1] = good_row();
    parsed = parse_rows(&arg, rows, 2);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.done.rows, 2);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.put, 1);
}

static void t_a_nested_value_last_in_the_type_is_stepped_over(ctest_t *test) {
    static sale_text rows[2];
    viva_arg arg = bench_window_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    rows[0] = row_with(ROW_TYPE, "{'TransactionTypeId':7,'Name':{'Text':['Card','Charge']}}");
    rows[1] = good_row();
    parsed = parse_rows(&arg, rows, 2);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.commands, 2);
    CHECK_EQ_U64(test, sale_at(0).type, 7);
    CHECK_EQ_I64(test, sale_at(0).amount_cents, 300);
    CHECK_EQ_U64(test, sale_at(1).type, 5);
}

static uint8_t flags_at(uint32_t nth) {
    return sale_at(nth).flags;
}

static uint32_t terminal_at(uint32_t nth) {
    return sale_at(nth).terminal;
}

static void t_the_till_flag_follows_the_terminal_list(ctest_t *test) {
    static sale_text rows[3];
    static viva_parse_config config;
    viva_arg arg = bench_window_arg();
    CHECK(test, viva_parse_bench_open());
    rows[0] = good_row();
    rows[1] = row_with(ROW_TERMINAL, "16000099");
    rows[2] = row_with(ROW_TERMINAL, "null");
    CHECK_EQ_U64(test, parse_rows(&arg, rows, 3).commands, 3);
    CHECK_EQ_U64(test, flags_at(1), BANK_SALE_TILL);
    CHECK_EQ_U64(test, flags_at(2), BANK_SALE_TILL);
    CHECK_EQ_U64(test, terminal_at(2), 0);
    memset(&config, 0, sizeof config);
    config.terminal_count = 2;
    config.terminals[0] = 16000002;
    config.terminals[1] = 16000001;
    viva_parse_bench_set_config(&config);
    CHECK_EQ_U64(test, parse_rows(&arg, rows, 3).commands, 3);
    CHECK_EQ_U64(test, flags_at(0), BANK_SALE_TILL);
    CHECK_EQ_U64(test, flags_at(1), 0);
    CHECK_EQ_U64(test, flags_at(2), 0);
}

static void t_the_till_flag_follows_a_folded_config_set(ctest_t *test) {
    static sale_text rows[3];
    viva_config_set config;
    viva_arg arg = bench_window_arg();
    CHECK(test, viva_parse_bench_open());
    rows[0] = good_row();
    rows[1] = row_with(ROW_TERMINAL, "16000099");
    rows[2] = row_with(ROW_TERMINAL, "null");
    memset(&config, 0, sizeof config);
    config.terminal_count = 255;
    for (uint32_t index = 0; index < VIVA_CONFIG_TERMINALS; index++) config.terminals[index] = 16000050u + index;
    config.terminals[0] = 16000002;
    config.terminals[15] = 16000099;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true), EVTEST_OK);
    CHECK_EQ_U64(test, parse_rows(&arg, rows, 3).commands, 3);
    CHECK_EQ_U64(test, flags_at(0), 0);
    CHECK_EQ_U64(test, flags_at(1), BANK_SALE_TILL);
    CHECK_EQ_U64(test, flags_at(2), 0);
    config.terminal_count = 1;
    config.terminals[0] = 16000001;
    CHECK_EQ_I64(test, viva_parse_bench_fold(VIVA_CONFIG_SET, &config, sizeof config, true), EVTEST_OK);
    CHECK_EQ_U64(test, parse_rows(&arg, rows, 3).commands, 3);
    CHECK_EQ_U64(test, flags_at(0), BANK_SALE_TILL);
    CHECK_EQ_U64(test, flags_at(1), 0);
}

static int64_t mark_at(uint32_t nth) {
    bank_cardpay_mark mark = {-1};
    if (!bench_take(OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO, nth, &mark, sizeof mark)) return -1;
    return mark.up_to_utc;
}

static void t_the_configured_start_comes_first_and_the_pass_mark_last(ctest_t *test) {
    static sale_text rows[2];
    viva_parse_config config;
    viva_arg arg = viva_parse_bench_arg();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    bench_start_config(&config);
    viva_parse_bench_set_config(&config);
    rows[0] = good_row();
    rows[1] = row_with(ROW_ID, "'bad'");
    arg.flags = VIVA_ARG_FIRST_WINDOW | VIVA_ARG_LAST_WINDOW;
    arg.mark_utc = MARK_UTC;
    parsed = parse_rows(&arg, rows, 2);
    CHECK_EQ_U64(test, parsed.commands, 3);
    CHECK_EQ_I64(test, mark_at(0), BENCH_WINTER_FROM);
    CHECK_EQ_U64(test, bench_kind_at(1), OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_SALE);
    CHECK_EQ_I64(test, mark_at(1), MARK_UTC);
    CHECK_EQ_U64(test, bench_kind_at(2), OUTSIDE_FOREIGN_BANK_CARDPAY_PUT_TAKEN_UP_TO);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_STARTED_FROM_CONFIG | VIVA_DONE_MARKED);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.put, 1);
    CHECK_EQ_I64(test, parsed.done.from_utc, BENCH_WINTER_FROM);
    CHECK_EQ_I64(test, parsed.done.to_utc, BENCH_WINTER_FROM + VIVA_PARSE_START_WINDOW_S);
}

static void t_no_mark_without_the_last_window_flag_or_a_mark(ctest_t *test) {
    viva_arg arg = bench_window_arg();
    sale_text row = good_row();
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    arg.mark_utc = MARK_UTC;
    arg.flags = VIVA_ARG_FIRST_WINDOW;
    parsed = parse_rows(&arg, &row, 1);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    arg.flags = VIVA_ARG_LAST_WINDOW;
    arg.mark_utc = 0;
    parsed = parse_rows(&arg, &row, 1);
    CHECK_EQ_U64(test, parsed.commands, 1);
    arg.mark_utc = MARK_UTC;
    parsed = parse_rows(&arg, NULL, 0);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_I64(test, mark_at(0), MARK_UTC);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_MARKED);
}

CTEST_SUITE("viva_parse_sales", {"a_card_charge_becomes_a_put_sale", t_a_card_charge_becomes_a_put_sale},
            {"a_card_charge_counts_one_row_in_its_window", t_a_card_charge_counts_one_row_in_its_window},
            {"every_status_letter_is_mapped", t_every_status_letter_is_mapped},
            {"tips_null_tips_and_numbers_as_strings_are_read", t_tips_null_tips_and_numbers_as_strings_are_read},
            {"a_refund_with_a_parent_carries_the_parent_flag", t_a_refund_with_a_parent_carries_the_parent_flag},
            {"another_currency_is_skipped_and_counted", t_another_currency_is_skipped_and_counted},
            {"invalid_rows_are_skipped_and_counted", t_invalid_rows_are_skipped_and_counted},
            {"a_row_that_is_not_an_object_is_skipped", t_a_row_that_is_not_an_object_is_skipped},
            {"an_empty_type_skips_only_its_row", t_an_empty_type_skips_only_its_row},
            {"a_nested_value_last_in_the_type_is_stepped_over", t_a_nested_value_last_in_the_type_is_stepped_over},
            {"the_till_flag_follows_the_terminal_list", t_the_till_flag_follows_the_terminal_list},
            {"the_till_flag_follows_a_folded_config_set", t_the_till_flag_follows_a_folded_config_set},
            {"the_configured_start_comes_first_and_the_pass_mark_last",
             t_the_configured_start_comes_first_and_the_pass_mark_last},
            {"no_mark_without_the_last_window_flag_or_a_mark", t_no_mark_without_the_last_window_flag_or_a_mark})
