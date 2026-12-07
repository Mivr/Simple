#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices/tests/invoices_bench.h"

enum { GROSS = 1u << (MONEY_INVOICES_FIELD_GROSS - 1) };

static money_invoices_slice before;

static void t_the_module_declares_its_handlers_and_reads(ctest_t *test) {
    CHECK_EQ_STR(test, invoices_module.name, "invoices.invoices");
    CHECK_EQ_U64(test, invoices_module.handler_count, 7);
    CHECK_EQ_U64(test, invoices_module.read_count, 3);
    CHECK_EQ_U64(test, invoices_module.state_bytes, 0);
    CHECK_EQ_U64(test, invoices_module.selector_count, 0);
    CHECK_EQ_STR(test, invoices_module.reads[0].selector, "money.invoices");
    CHECK_EQ_STR(test, invoices_module.reads[1].selector, "money.ledger_shared");
    CHECK_EQ_STR(test, invoices_module.reads[2].selector, "money.bank");
    CHECK_EQ_U64(test, invoices_module.reads[0].bytes, sizeof(money_invoices_slice));
    CHECK_EQ_U64(test, invoices_module.handlers[6].kind, INVOICES_SET_PAYMENT);
    CHECK_EQ_U64(test, invoices_module.handlers[6].emit_count, 2);
}

static void t_the_module_opens_in_the_kit_with_the_shared_invoices(ctest_t *test) {
    CHECK(test, invoices_bench_open());
    CHECK(test, bench_invoices() != NULL);
    CHECK_EQ_U64(test, money_invoices_count(bench_invoices()), 0);
    CHECK(test, !evtest_kit_spoiled(invoices_bench_kit()));
}

static void t_commands_through_the_kit_give_their_facts(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS);
    invoices_link_payment link = bench_link_of(1, INVOICES_PAID_BY_LEDGER, 0, 0);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, invoices_bench_add_file(1), 1);
    CHECK(test, invoices_bench_caused_by_the_request());
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    CHECK_EQ_U64(test, invoices_bench_kind(0), INVOICES_READING_SET);
    correction.correct.invoice = 2;
    correction.correct.gross_cents = 777;
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_kind(0), INVOICES_CORRECTED);
    CHECK_EQ_U64(test, invoices_bench_kind(1), INVOICES_ANSWERED_LIST);
    link.invoice = 2;
    link.entry = bench_ledger_entry(LEDGER_SHARED_OUT, 0);
    CHECK_EQ_U64(test, bench_send_link(&link, ""), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_kind(0), INVOICES_PAYMENT_SET);
    CHECK_EQ_U64(test, bench_send_unlink(2), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_kind(0), INVOICES_PAYMENT_SET);
    CHECK_EQ_U64(test, bench_send_mark(1, "a receipt"), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_kind(0), INVOICES_MARKED);
    CHECK(test, invoices_bench_caused_by_the_request());
    CHECK_EQ_U64(test, bench_invoices()->n_rejected, 0);
    CHECK(test, !evtest_kit_spoiled(invoices_bench_kit()));
}

static void t_replaying_the_journal_rebuilds_the_invoices_state(ctest_t *test) {
    bench_correction correction = bench_correction_of(1, GROSS);
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_add_read(1), 1);
    CHECK_EQ_U64(test, bench_add_read(2), 2);
    correction.correct.gross_cents = 5;
    CHECK_EQ_U64(test, bench_send_correction(&correction), EVTEST_OK);
    CHECK_EQ_U64(test, bench_send_mark(2, "duplicate scan"), EVTEST_OK);
    CHECK_EQ_U64(test, bench_send_mark(2, "again"), EVTEST_OK);
    memcpy(&before, bench_invoices(), sizeof before);
    CHECK_EQ_U64(test, evtest_kit_refold(invoices_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&before, bench_invoices(), sizeof before) == 0);
    CHECK_EQ_U64(test, before.n_rejected, 1);
}

static void t_direct_and_kit_give_the_same_outputs(ctest_t *test) {
    static bench_record kit_record;
    static bench_record direct_record;
    bench_file file = bench_file_of(4);
    uint32_t outputs;
    CHECK(test, invoices_bench_open());
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    outputs = invoices_bench_outputs();
    CHECK(test, invoices_bench_output_at(1, &kit_record));
    CHECK(test, bench_open_direct());
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_bench_outputs(), outputs);
    CHECK(test, invoices_bench_output_at(1, &direct_record));
    CHECK_EQ_MEM(test, kit_record.bytes, kit_record.length, direct_record.bytes, direct_record.length);
}

static void t_an_answer_echoes_the_call(ctest_t *test) {
    bench_file file = bench_file_of(1);
    invoices_answered_files answer;
    invoices_answered_list list;
    CHECK(test, invoices_bench_open());
    file.file.call.ticket.conn = 0x0102030405060708u;
    file.file.call.starts = 99;
    CHECK_EQ_U64(test, bench_send_file(&file), EVTEST_OK);
    answer = bench_files_answer();
    CHECK_EQ_MEM(test, &answer.call, sizeof answer.call, &file.file.call, sizeof file.file.call);
    CHECK_EQ_U64(test, bench_send_mark(1, "no"), EVTEST_OK);
    list = bench_list_answer();
    CHECK_EQ_U64(test, list.call.ticket.person, BENCH_PERSON);
    CHECK_EQ_U64(test, list.call.address.slot, BENCH_SLOT);
}

CTEST_SUITE("invoices_module",
    {"the_module_declares_its_handlers_and_reads", t_the_module_declares_its_handlers_and_reads},
    {"the_module_opens_in_the_kit_with_the_shared_invoices", t_the_module_opens_in_the_kit_with_the_shared_invoices},
    {"commands_through_the_kit_give_their_facts", t_commands_through_the_kit_give_their_facts},
    {"replaying_the_journal_rebuilds_the_invoices_state", t_replaying_the_journal_rebuilds_the_invoices_state},
    {"direct_and_kit_give_the_same_outputs", t_direct_and_kit_give_the_same_outputs},
    {"an_answer_echoes_the_call", t_an_answer_echoes_the_call})
