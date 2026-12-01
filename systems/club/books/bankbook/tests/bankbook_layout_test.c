#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/bankbook/tests/bbfx.h"

static void t_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(bankbook_account_t), 72);
    CHECK_EQ_U64(test, offsetof(bankbook_account_t, iban), 16);
    CHECK_EQ_U64(test, offsetof(bankbook_account_t, label), 50);
    CHECK_EQ_U64(test, offsetof(bankbook_account_t, reserved2), 70);
    CHECK_EQ_U64(test, sizeof(bankbook_statement_t), 64);
    CHECK_EQ_U64(test, offsetof(bankbook_statement_t, file), 12);
    CHECK_EQ_U64(test, offsetof(bankbook_statement_t, checksum), 40);
    CHECK_EQ_U64(test, offsetof(bankbook_statement_t, void_reason), 56);
    CHECK_EQ_U64(test, sizeof(bankbook_line_t), 72);
    CHECK_EQ_U64(test, offsetof(bankbook_line_t, amount_cents), 16);
    CHECK_EQ_U64(test, offsetof(bankbook_line_t, bank_ref), 32);
    CHECK_EQ_U64(test, offsetof(bankbook_line_t, seq), 54);
    CHECK_EQ_U64(test, offsetof(bankbook_line_t, void_reason), 58);
    CHECK_EQ_U64(test, sizeof(bankbook_void_t), 24);
    CHECK_EQ_U64(test, offsetof(bankbook_void_t, decided_utc), 16);
    CHECK_EQ_U64(test, sizeof(bankbook_rejected_t), 16);
    CHECK_EQ_U64(test, offsetof(bankbook_rejected_t, command), 8);
    CHECK_EQ_U64(test, offsetof(bankbook_rejected_t, field), 11);
    CHECK_EQ_U64(test, sizeof(textparts_part_t), 72);
}

static void t_the_slice_and_the_reports_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(bankbook_text_ref_t), 8);
    CHECK_EQ_U64(test, sizeof(bankbook_line_rec_t), 96);
    CHECK_EQ_U64(test, offsetof(bankbook_slice_t, statements), 1152);
    CHECK_EQ_U64(test, offsetof(bankbook_slice_t, lines), 66688);
    CHECK_EQ_U64(test, offsetof(bankbook_slice_t, pool), 1639552);
    CHECK_EQ_U64(test, offsetof(bankbook_slice_t, n_accounts), 3736704);
    CHECK_EQ_U64(test, offsetof(bankbook_slice_t, n_refused), 3736724);
    CHECK_EQ_U64(test, sizeof(bankbook_slice_t), 3736736);
    CHECK_EQ_U64(test, sizeof(bankbook_coverage_t), 48);
    CHECK_EQ_U64(test, offsetof(bankbook_coverage_t, closing_cents), 24);
    CHECK_EQ_U64(test, sizeof(bankbook_space_t), 32);
    CHECK_EQ_U64(test, BANKBOOK_SLICE, 56);
}

static void t_type_ids_follow_the_contract_table(ctest_t *test) {
    CHECK_EQ_U64(test, BANKBOOK_PUT_ACCOUNT, 0x1000);
    CHECK_EQ_U64(test, BANKBOOK_PUT_STATEMENT, 0x1001);
    CHECK_EQ_U64(test, BANKBOOK_PUT_LINE, 0x1002);
    CHECK_EQ_U64(test, BANKBOOK_PUT_TEXT, 0x1003);
    CHECK_EQ_U64(test, BANKBOOK_VOID, 0x1004);
    CHECK_EQ_U64(test, BANKBOOK_ACCOUNT_SET, 0x1040);
    CHECK_EQ_U64(test, BANKBOOK_STATEMENT_SET, 0x1041);
    CHECK_EQ_U64(test, BANKBOOK_LINE_SET, 0x1042);
    CHECK_EQ_U64(test, BANKBOOK_TEXT_SET, 0x1043);
    CHECK_EQ_U64(test, BANKBOOK_REJECTED, 0x1044);
    CHECK_EQ_U64(test, BANKBOOK_VOIDED, 0x1045);
}

static void t_the_type_table_passes_the_event_check(ctest_t *test) {
    size_t row;
    CHECK(test, ev_table_check(bankbook_types, bankbook_n_types));
    CHECK_EQ_U64(test, bankbook_n_types, 11);
    for (row = 0; row < bankbook_n_types; row++) {
        uint16_t kind = (uint16_t)(bankbook_types[row].id & 0xC0u);
        CHECK_EQ_U64(test, bankbook_types[row].cls, kind == CLUB_FACTS_AT ? EV_DURABLE : EV_EPHEMERAL);
        CHECK_EQ_U64(test, bankbook_types[row].ver, BANKBOOK_TYPE_VERSION);
    }
}

static void t_the_module_folds_its_slice_and_reads_monthend(ctest_t *test) {
    const club_reactor_t *reactor = &bankbook_module.reactors[0];
    CHECK(test, strcmp(bankbook_module.name, "bankbook") == 0);
    CHECK_EQ_U64(test, bankbook_module.n_folds, 1);
    CHECK_EQ_U64(test, bankbook_module.folds[0].slice, BANKBOOK_SLICE);
    CHECK_EQ_U64(test, bankbook_module.folds[0].bytes, sizeof(bankbook_slice_t));
    CHECK_EQ_U64(test, bankbook_module.folds[0].n_in, 6);
    CHECK_EQ_U64(test, bankbook_module.n_reactors, 1);
    CHECK_EQ_U64(test, reactor->n_in, 5);
    CHECK_EQ_U64(test, reactor->n_reads, 2);
    CHECK_EQ_U64(test, reactor->reads[0], BANKBOOK_SLICE);
    CHECK_EQ_U64(test, reactor->reads[1], MONTHEND_SLICE);
    CHECK_EQ_U64(test, reactor->n_emits, 6);
    CHECK_EQ_U64(test, reactor->max_emit, BANKBOOK_MAX_EMIT);
    CHECK_EQ_U64(test, reactor->rank, CLUB_RANK_DOMAIN);
}

static void t_null_arguments_and_foreign_events_produce_nothing(ctest_t *test) {
    static bankbook_slice_t book;
    static monthend_slice_t months;
    const void *slices[2] = {&book, NULL};
    bankbook_account_t account = bbfx_account("main-bank", BBFX_EUR, bbfx_day("2026-01-01"));
    ev_t command = bbfx_ev(BANKBOOK_PUT_ACCOUNT, &account, sizeof account);
    ev_t fact = bbfx_ev(BANKBOOK_ACCOUNT_SET, &account, sizeof account);
    ev_t out[1];
    rx_emit_t emit = {out, 0, 1};
    bankbook_react(slices, &command, &emit);
    slices[1] = &months;
    bankbook_react(slices, NULL, &emit);
    bankbook_react(slices, &fact, &emit);
    command.h.ver = 2;
    bankbook_react(slices, &command, &emit);
    bankbook_fold(NULL, &fact);
    bankbook_fold(&book, NULL);
    CHECK_EQ_U64(test, emit.n, 0);
    CHECK_EQ_U64(test, book.n_accounts, 0);
}

CTEST_SUITE("bankbook_layout",
    {"payloads_are_pinned", t_payloads_are_pinned},
    {"the_slice_and_the_reports_are_pinned", t_the_slice_and_the_reports_are_pinned},
    {"type_ids_follow_the_contract_table", t_type_ids_follow_the_contract_table},
    {"the_type_table_passes_the_event_check", t_the_type_table_passes_the_event_check},
    {"the_module_folds_its_slice_and_reads_monthend", t_the_module_folds_its_slice_and_reads_monthend},
    {"null_arguments_and_foreign_events_produce_nothing", t_null_arguments_and_foreign_events_produce_nothing})
