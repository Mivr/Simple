#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivawire/tests/vivafx.h"

static const char iban_one[] = "BG32ZZZZ00001234567890";
static const char iban_two[] = "BG37ZZZZ00009876543210";
static const char iban_three[] = "BG45ZZZZ00005555555555";
static const char cyrillic_name[] =
    "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
    "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96"
    "\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96\xD0\x96";

static void sent_session(viva_session_t *session) {
    memset(session, 0, sizeof *session);
    session->sent = VIVA_SENT_OP;
}

static wallet_beneficiary_t payee_at(size_t index) {
    wallet_beneficiary_t payee;
    if (!vivafx_payload(index, WALLET_PUT_BENEFICIARY, &payee, sizeof payee)) memset(&payee, 0xEE, sizeof payee);
    return payee;
}

static wallet_name_t name_at(size_t index) {
    wallet_name_t name;
    if (!vivafx_payload(index, WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name)) memset(&name, 0xEE, sizeof name);
    return name;
}

static bool id_bytes(const char *uuid, uint8_t account[CLUB_ID_BYTES]) {
    return club_id_from_uuid_text(account, uuid, strlen(uuid));
}

static bool account_is(size_t index, const uint8_t *account, const uint8_t *prev) {
    wallet_beneficiary_t payee = payee_at(index);
    return memcmp(payee.account, account, CLUB_ID_BYTES) == 0 && memcmp(payee.prev_account, prev, CLUB_ID_BYTES) == 0;
}

static bool iban_is(size_t index, const char *iban) {
    wallet_beneficiary_t payee = payee_at(index);
    return payee.iban_len == strlen(iban) && memcmp(payee.iban, iban, payee.iban_len) == 0;
}

static bool marked(size_t index, uint8_t flags, uint16_t currency) {
    wallet_beneficiary_t payee = payee_at(index);
    return payee.flags == flags && payee.currency == currency;
}

static vivafx_parsed_t parse_payees(viva_session_t *session, const char *json) {
    viva_arg_t arg = vivafx_arg(VIVAFX_WINTER_NOW);
    return vivafx_parse(session, VIVA_OP_BENEFICIARIES, &arg, json);
}

static void t_unsorted_rows_come_out_sorted_with_the_prev_chain_and_an_end(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    static uint8_t first[CLUB_ID_BYTES], second[CLUB_ID_BYTES], third[CLUB_ID_BYTES], zero[CLUB_ID_BYTES];
    sent_session(&session);
    parsed = parse_payees(&session,
                          "[{'BankAccountId':'a0000000-0000-4000-8000-000000000003','Iban':'BG45ZZZZ00005555555555',"
                          "'BeneficiaryName':'Third Ltd','FriendlyName':null,'CurrencyCode':null,'IsArchived':true},"
                          "{'BankAccountId':'A0000000-0000-4000-8000-000000000001','Iban':'bg32 zzzz 0000 1234 5678 90',"
                          "'BeneficiaryName':'First Ltd','FriendlyName':'first','CurrencyCode':'978','IsArchived':false},"
                          "{'BankAccountId':'a0000000000040008000000000000002','Iban':'BG37ZZZZ00009876543210',"
                          "'BankId':'X','VerificationRetries':0}]");
    CHECK(t, id_bytes("a0000000-0000-4000-8000-000000000001", first));
    CHECK(t, id_bytes("a0000000-0000-4000-8000-000000000002", second));
    CHECK(t, id_bytes("a0000000-0000-4000-8000-000000000003", third));
    CHECK_EQ_U64(t, parsed.done.answer, VIVA_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.commands, 10);
    CHECK_EQ_U64(t, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK_EQ_U64(t, parsed.done.put, 9);
    CHECK(t, account_is(0, first, zero));
    CHECK(t, iban_is(0, iban_one));
    CHECK(t, marked(0, 0, 978));
    CHECK(t, account_is(3, second, first));
    CHECK(t, iban_is(3, iban_two));
    CHECK(t, account_is(6, third, second));
    CHECK(t, iban_is(6, iban_three));
    CHECK(t, marked(6, WALLET_BENEFICIARY_ARCHIVED, 0));
    CHECK(t, account_is(9, zero, third));
}

static void t_both_names_follow_each_beneficiary(ctest_t *t) {
    static viva_session_t session;
    wallet_name_t name, friendly;
    sent_session(&session);
    CHECK_EQ_U64(t, parse_payees(&session, "[{'BankAccountId':42,'Iban':'BG32ZZZZ00001234567890',"
                                           "'BeneficiaryName':'Tab\\there','FriendlyName':null}]")
                        .commands,
                 4);
    name = name_at(1);
    friendly = name_at(2);
    CHECK_EQ_U64(t, name.account[0], 42);
    CHECK_EQ_U64(t, name.field, WALLET_NAME_BENEFICIARY);
    CHECK_EQ_U64(t, name.len, 8);
    CHECK_EQ_MEM(t, name.text, name.len, "Tab here", 8);
    CHECK_EQ_U64(t, name.flags, 0);
    CHECK_EQ_U64(t, friendly.field, WALLET_NAME_FRIENDLY);
    CHECK_EQ_U64(t, friendly.len, 0);
    CHECK_EQ_U64(t, (uint8_t)friendly.text[0], 0);
}

static void t_a_long_cyrillic_name_is_cut_on_a_character_boundary(ctest_t *t) {
    static viva_session_t session;
    wallet_name_t name;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("[{'BankAccountId':'77','Iban':'BG32ZZZZ00001234567890','BeneficiaryName':'");
    vivafx_text_add(cyrillic_name);
    vivafx_text_add("'}]");
    CHECK_EQ_U64(t, vivafx_parse_body(&session, VIVA_OP_BENEFICIARIES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW},
                                      200, vivafx_text())
                        .commands,
                 4);
    name = name_at(1);
    CHECK_EQ_U64(t, name.len, 52);
    CHECK_EQ_U64(t, name.flags, WALLET_NAME_FLAG_CUT);
    CHECK_EQ_MEM(t, name.text, 52, cyrillic_name, 52);
}

static void t_a_duplicate_id_is_skipped_and_ends_nothing(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    sent_session(&session);
    parsed = parse_payees(&session, "[{'BankAccountId':5,'Iban':'BG32ZZZZ00001234567890'},"
                                    "{'BankAccountId':'5','Iban':'BG37ZZZZ00009876543210'}]");
    CHECK_EQ_U64(t, parsed.commands, 3);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.done.flags, 0);
    CHECK(t, iban_is(0, iban_one));
}

static void t_one_invalid_row_withholds_the_end_marker(ctest_t *t) {
    static const char *const bad_rows[] = {
        "{'BankAccountId':6,'Iban':'BG33ZZZZ00001234567890'}", "{'BankAccountId':6}",
        "{'Iban':'BG37ZZZZ00009876543210'}",                   "{'BankAccountId':0,'Iban':'BG37ZZZZ00009876543210'}",
        "{'BankAccountId':'00000000-0000-0000-0000-000000000000','Iban':'BG37ZZZZ00009876543210'}",
        "{'BankAccountId':6,'Iban':'BG37ZZZZ00009876543210','IsArchived':1}",
        "{'BankAccountId':6,'Iban':'BG37ZZZZ00009876543210','CurrencyCode':'EUR'}",
        "{'BankAccountId':6,'Iban':'BG37ZZZZ00009876543210','BeneficiaryName':5}",
        "{'BankAccountId':1.5,'Iban':'BG37ZZZZ00009876543210'}", "7"};
    size_t index;
    for (index = 0; index < sizeof bad_rows / sizeof bad_rows[0]; index++) {
        static viva_session_t session;
        vivafx_parsed_t parsed;
        sent_session(&session);
        vivafx_text_reset();
        vivafx_text_add("[{'BankAccountId':5,'Iban':'BG32ZZZZ00001234567890'},");
        vivafx_text_add(bad_rows[index]);
        vivafx_text_add("]");
        parsed = vivafx_parse_body(&session, VIVA_OP_BENEFICIARIES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW}, 200,
                                   vivafx_text());
        CHECK_EQ_U64(t, parsed.commands, 3);
        CHECK_EQ_U64(t, parsed.done.skipped, 1);
        CHECK_EQ_U64(t, parsed.done.flags, 0);
    }
}

static bool previous_unknown(size_t index, uint8_t number) {
    wallet_beneficiary_t payee = payee_at(index);
    return payee.account[0] == number && memcmp(payee.prev_account, payee.account, CLUB_ID_BYTES) == 0;
}

static void t_a_skipped_row_leaves_every_previous_unknown_and_marks_none_gone(ctest_t *t) {
    static const char *const bad_rows[] = {"{'BankAccountId':6,'Iban':'BG33ZZZZ00001234567890'}",
                                           "{'Iban':'BG37ZZZZ00009876543210'}", "{'BankAccountId':6}", "7"};
    size_t index;
    for (index = 0; index < sizeof bad_rows / sizeof bad_rows[0]; index++) {
        static viva_session_t session;
        vivafx_parsed_t parsed;
        sent_session(&session);
        vivafx_text_reset();
        vivafx_text_add("[{'BankAccountId':8,'Iban':'BG45ZZZZ00005555555555'},");
        vivafx_text_add(bad_rows[index]);
        vivafx_text_add(",{'BankAccountId':5,'Iban':'BG32ZZZZ00001234567890'}]");
        parsed = vivafx_parse_body(&session, VIVA_OP_BENEFICIARIES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW}, 200,
                                   vivafx_text());
        CHECK_EQ_U64(t, parsed.commands, 6);
        CHECK_EQ_U64(t, parsed.done.skipped, 1);
        CHECK_EQ_U64(t, parsed.done.flags, 0);
        CHECK(t, previous_unknown(0, 5));
        CHECK(t, previous_unknown(3, 8));
    }
}

static void t_more_than_128_rows_skip_the_rest_and_end_nothing(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    char row[96];
    int index;
    sent_session(&session);
    vivafx_text_reset();
    vivafx_text_add("[");
    for (index = 1; index <= WALLET_BENEFICIARIES_CAP + 1; index++) {
        CHECK(t, snprintf(row, sizeof row, "%s{'BankAccountId':%d,'Iban':'BG39ZZZZ00001111111111'}",
                          index == 1 ? "" : ",", index) > 0);
        vivafx_text_add(row);
    }
    vivafx_text_add("]");
    parsed = vivafx_parse_body(&session, VIVA_OP_BENEFICIARIES, &(viva_arg_t){.now_utc = VIVAFX_WINTER_NOW}, 200,
                               vivafx_text());
    CHECK_EQ_U64(t, parsed.done.rows, WALLET_BENEFICIARIES_CAP + 1);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.commands, 3 * WALLET_BENEFICIARIES_CAP);
    CHECK_EQ_U64(t, parsed.done.flags, 0);
}

static void t_an_empty_list_is_a_complete_list(ctest_t *t) {
    static viva_session_t session;
    vivafx_parsed_t parsed;
    uint8_t zero[CLUB_ID_BYTES] = {0};
    sent_session(&session);
    parsed = parse_payees(&session, "[]");
    CHECK_EQ_U64(t, parsed.commands, 1);
    CHECK_EQ_U64(t, parsed.done.flags, VIVA_DONE_LIST_COMPLETE);
    CHECK(t, account_is(0, zero, zero));
}

CTEST_SUITE("vivawire_payees",
            {"unsorted_rows_come_out_sorted_with_the_prev_chain_and_an_end",
             t_unsorted_rows_come_out_sorted_with_the_prev_chain_and_an_end},
            {"both_names_follow_each_beneficiary", t_both_names_follow_each_beneficiary},
            {"a_long_cyrillic_name_is_cut_on_a_character_boundary", t_a_long_cyrillic_name_is_cut_on_a_character_boundary},
            {"a_duplicate_id_is_skipped_and_ends_nothing", t_a_duplicate_id_is_skipped_and_ends_nothing},
            {"one_invalid_row_withholds_the_end_marker", t_one_invalid_row_withholds_the_end_marker},
            {"a_skipped_row_leaves_every_previous_unknown_and_marks_none_gone",
             t_a_skipped_row_leaves_every_previous_unknown_and_marks_none_gone},
            {"more_than_128_rows_skip_the_rest_and_end_nothing", t_more_than_128_rows_skip_the_rest_and_end_nothing},
            {"an_empty_list_is_a_complete_list", t_an_empty_list_is_a_complete_list})
