#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

static const char iban_one[] = "BG32ZZZZ00001234567890";
static const char iban_two[] = "BG37ZZZZ00009876543210";
static const char iban_three[] = "BG45ZZZZ00005555555555";
static const char cyrillic_name[] =
    "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
    "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
    "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96";
static const uint8_t zero[BANK_ID_BYTES];

static bank_wallet_beneficiary payee_at(uint32_t index) {
    bank_wallet_beneficiary payee;
    if (!bench_take_at(index, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY, &payee, sizeof payee)) {
        memset(&payee, 0xEE, sizeof payee);
    }
    return payee;
}

static bank_wallet_name name_at(uint32_t index) {
    bank_wallet_name name;
    if (!bench_take_at(index, OUTSIDE_FOREIGN_BANK_WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name)) {
        memset(&name, 0xEE, sizeof name);
    }
    return name;
}

static bool account_is(uint32_t index, const uint8_t *account, const uint8_t *prev) {
    bank_wallet_beneficiary payee = payee_at(index);
    return memcmp(payee.account, account, BANK_ID_BYTES) == 0 && memcmp(payee.prev_account, prev, BANK_ID_BYTES) == 0;
}

static bool iban_is(uint32_t index, const char *iban) {
    bank_wallet_beneficiary payee = payee_at(index);
    return payee.iban_len == strlen(iban) && memcmp(payee.iban, iban, payee.iban_len) == 0;
}

static bool marked(uint32_t index, uint8_t flags, uint16_t currency) {
    bank_wallet_beneficiary payee = payee_at(index);
    return payee.flags == flags && payee.currency == currency;
}

static bool chained(const uint8_t *first, const uint8_t *second, const uint8_t *third) {
    bool first_ok = account_is(0, first, zero) && iban_is(0, iban_one) && marked(0, 0, 978);
    bool second_ok = account_is(3, second, first) && iban_is(3, iban_two);
    bool third_ok = account_is(6, third, second) && iban_is(6, iban_three) && marked(6, BANK_BENEFICIARY_ARCHIVED, 0);
    return first_ok && second_ok && third_ok && account_is(9, zero, third);
}

static bench_parsed parse_payees(core_str_t json) {
    viva_arg arg = viva_parse_bench_arg();
    return bench_parse(VIVA_OP_BENEFICIARIES, &arg, 200, json);
}

static void t_unsorted_rows_come_out_sorted_with_the_prev_chain_and_an_end(ctest_t *test) {
    uint8_t first[BANK_ID_BYTES], second[BANK_ID_BYTES], third[BANK_ID_BYTES];
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_payees(fx_json(
        "[{'BankAccountId':'a0000000-0000-4000-8000-000000000003','Iban':'BG45ZZZZ00005555555555',"
        "'BeneficiaryName':'Third Ltd','FriendlyName':null,'CurrencyCode':null,'IsArchived':true},"
        "{'BankAccountId':'A0000000-0000-4000-8000-000000000001','Iban':'bg32 zzzz 0000 1234 5678 90',"
        "'BeneficiaryName':'First Ltd','FriendlyName':'first','CurrencyCode':'978','IsArchived':false},"
        "{'BankAccountId':'a0000000000040008000000000000002','Iban':'BG37ZZZZ00009876543210',"
        "'BankId':'X','VerificationRetries':0}]"));
    viva_parse_fx_id("a0000000-0000-4000-8000-000000000001", first);
    viva_parse_fx_id("a0000000-0000-4000-8000-000000000002", second);
    viva_parse_fx_id("a0000000-0000-4000-8000-000000000003", third);
    CHECK_EQ_U64(test, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.commands, 10);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK_EQ_U64(test, parsed.done.put, 9);
    CHECK(test, chained(first, second, third));
}

static void t_both_names_follow_each_beneficiary(ctest_t *test) {
    bank_wallet_name name, friendly;
    CHECK(test, viva_parse_bench_open());
    CHECK_EQ_U64(test,
                 parse_payees(fx_json("[{'BankAccountId':42,'Iban':'BG32ZZZZ00001234567890',"
                                      "'BeneficiaryName':'Tab\\there','FriendlyName':null}]"))
                     .commands,
                 4);
    name = name_at(1);
    friendly = name_at(2);
    CHECK_EQ_U64(test, name.account[0], 42);
    CHECK_EQ_U64(test, name.field, BANK_NAME_BENEFICIARY);
    CHECK_EQ_U64(test, name.len, 8);
    CHECK_EQ_MEM(test, name.text, name.len, "Tab here", 8);
    CHECK_EQ_U64(test, name.flags, 0);
    CHECK_EQ_U64(test, friendly.field, BANK_NAME_FRIENDLY);
    CHECK_EQ_U64(test, friendly.len, 0);
    CHECK_EQ_U64(test, (uint8_t)friendly.text[0], 0);
}

static void t_a_long_cyrillic_name_is_cut_on_a_character_boundary(ctest_t *test) {
    bank_wallet_name name;
    CHECK(test, viva_parse_bench_open());
    viva_parse_fx_reset();
    fx_put("[{'BankAccountId':'77','Iban':'BG32ZZZZ00001234567890','BeneficiaryName':'");
    fx_put(cyrillic_name);
    fx_put("'}]");
    CHECK_EQ_U64(test, parse_payees(fx_doc()).commands, 4);
    name = name_at(1);
    CHECK_EQ_U64(test, name.len, 52);
    CHECK_EQ_U64(test, name.flags, BANK_NAME_CUT);
    CHECK_EQ_MEM(test, name.text, 52, cyrillic_name, 52);
}

static void t_a_duplicate_id_is_skipped_and_ends_nothing(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_payees(fx_json("[{'BankAccountId':5,'Iban':'BG32ZZZZ00001234567890'},"
                                  "{'BankAccountId':'5','Iban':'BG37ZZZZ00009876543210'}]"));
    CHECK_EQ_U64(test, parsed.commands, 3);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK(test, iban_is(0, iban_one));
}

static void t_one_invalid_row_withholds_the_end_marker(ctest_t *test) {
    static const char *const bad_rows[] = {
        "{'BankAccountId':6,'Iban':'BG33ZZZZ00001234567890'}", "{'BankAccountId':6}",
        "{'Iban':'BG37ZZZZ00009876543210'}",                   "{'BankAccountId':0,'Iban':'BG37ZZZZ00009876543210'}",
        "{'BankAccountId':'00000000-0000-0000-0000-000000000000','Iban':'BG37ZZZZ00009876543210'}",
        "{'BankAccountId':6,'Iban':'BG37ZZZZ00009876543210','IsArchived':1}",
        "{'BankAccountId':6,'Iban':'BG37ZZZZ00009876543210','CurrencyCode':'EUR'}",
        "{'BankAccountId':6,'Iban':'BG37ZZZZ00009876543210','BeneficiaryName':5}",
        "{'BankAccountId':1.5,'Iban':'BG37ZZZZ00009876543210'}", "7"};
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof bad_rows / sizeof bad_rows[0]; index++) {
        bench_parsed parsed;
        viva_parse_fx_reset();
        fx_put("[{'BankAccountId':5,'Iban':'BG32ZZZZ00001234567890'},");
        fx_put(bad_rows[index]);
        fx_put("]");
        parsed = parse_payees(fx_doc());
        CHECK_EQ_U64(test, parsed.commands, 3);
        CHECK_EQ_U64(test, parsed.done.skipped, 1);
        CHECK_EQ_U64(test, parsed.done.flags, 0);
    }
}

static bool previous_unknown(uint32_t index, uint8_t number) {
    bank_wallet_beneficiary payee = payee_at(index);
    return payee.account[0] == number && memcmp(payee.prev_account, payee.account, BANK_ID_BYTES) == 0;
}

static void t_a_skipped_row_leaves_every_previous_unknown(ctest_t *test) {
    static const char *const bad_rows[] = {"{'BankAccountId':6,'Iban':'BG33ZZZZ00001234567890'}",
                                           "{'Iban':'BG37ZZZZ00009876543210'}", "{'BankAccountId':6}", "7"};
    CHECK(test, viva_parse_bench_open());
    for (size_t index = 0; index < sizeof bad_rows / sizeof bad_rows[0]; index++) {
        bench_parsed parsed;
        viva_parse_fx_reset();
        fx_put("[{'BankAccountId':8,'Iban':'BG45ZZZZ00005555555555'},");
        fx_put(bad_rows[index]);
        fx_put(",{'BankAccountId':5,'Iban':'BG32ZZZZ00001234567890'}]");
        parsed = parse_payees(fx_doc());
        CHECK_EQ_U64(test, parsed.commands, 6);
        CHECK_EQ_U64(test, parsed.done.skipped, 1);
        CHECK_EQ_U64(test, parsed.done.flags, 0);
        CHECK(test, previous_unknown(0, 5));
        CHECK(test, previous_unknown(3, 8));
    }
}

static void t_more_than_128_rows_skip_the_rest_and_end_nothing(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_payees(fx_payee_page(VIVA_PARSE_PAYEES_MAX + 1));
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.rows, VIVA_PARSE_PAYEES_MAX + 1);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.commands, 3 * VIVA_PARSE_PAYEES_MAX);
    CHECK_EQ_U64(test, viva_parse_bench_total(), 3 * VIVA_PARSE_PAYEES_MAX + 2 * (parsed.steps - 1) + 1);
    CHECK_EQ_U64(test, parsed.done.flags, 0);
    CHECK_EQ_U64(test, parsed.steps, VIVA_PARSE_PAYEES_MAX / VIVA_PARSE_PAYEES_SLICE);
}

static void t_an_empty_list_is_a_complete_list(ctest_t *test) {
    bench_parsed parsed;
    CHECK(test, viva_parse_bench_open());
    parsed = parse_payees(fx_json("[]"));
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK_EQ_U64(test, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK(test, account_is(0, zero, zero));
}

CTEST_SUITE("viva_parse_payees",
            {"unsorted_rows_come_out_sorted_with_the_prev_chain_and_an_end",
             t_unsorted_rows_come_out_sorted_with_the_prev_chain_and_an_end},
            {"both_names_follow_each_beneficiary", t_both_names_follow_each_beneficiary},
            {"a_long_cyrillic_name_is_cut_on_a_character_boundary", t_a_long_cyrillic_name_is_cut_on_a_character_boundary},
            {"a_duplicate_id_is_skipped_and_ends_nothing", t_a_duplicate_id_is_skipped_and_ends_nothing},
            {"one_invalid_row_withholds_the_end_marker", t_one_invalid_row_withholds_the_end_marker},
            {"a_skipped_row_leaves_every_previous_unknown", t_a_skipped_row_leaves_every_previous_unknown},
            {"more_than_128_rows_skip_the_rest_and_end_nothing", t_more_than_128_rows_skip_the_rest_and_end_nothing},
            {"an_empty_list_is_a_complete_list", t_an_empty_list_is_a_complete_list})
