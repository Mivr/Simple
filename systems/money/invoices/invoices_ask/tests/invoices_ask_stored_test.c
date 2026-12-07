#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

static bool held(uint32_t invoices, uint32_t entries) {
    if (!ask_bench_start()) return false;
    ask_bench_invoices_held(invoices);
    ask_bench_entries_held(entries);
    return true;
}

static void t_stored_counts_past_the_caps_reach_only_the_last_slot(ctest_t *test) {
    invoices_link_payment cash = {.invoice = 8192, .entry = 6144, .paid_by = INVOICES_PAID_BY_LEDGER};
    CHECK(test, held(UINT32_MAX, UINT32_MAX));
    CHECK(test, ask_bench_sends_unlink("{\"invoice_id\":8192}", 8192));
    CHECK(test, ask_bench_sends_link("{\"invoice_id\":8192,\"cash_entry_id\":6144}", &cash, NULL));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_UNLINK, "{\"invoice_id\":8193}",
                                  "invoice_id: give a whole number from 1 to 8192."));
    CHECK(test, held(MONEY_INVOICES_CAP + 1u, LEDGER_SHARED_ENTRIES_CAP + 1u));
    CHECK(test, ask_bench_sends_link("{\"invoice_id\":8192,\"cash_entry_id\":6144}", &cash, NULL));
}

static void t_stored_counts_below_the_id_refuse_it(ctest_t *test) {
    CHECK(test, held(8191, 6143));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_UNLINK, "{\"invoice_id\":8192}", "invoice_id: no invoice 8192."));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_LINK, "{\"invoice_id\":8191,\"cash_entry_id\":6144}",
                                  "cash_entry_id: no entry 6144 in the cash ledger."));
    CHECK(test, held(0, 0));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_MARK, "{\"invoice_id\":1,\"reason\":\"r\"}", "invoice_id: no invoice 1."));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_LINK, "{\"invoice_id\":1,\"cash_entry_id\":1}", "invoice_id: no invoice 1."));
}

static void t_a_checksum_names_the_first_invoice_held_with_it(ctest_t *test) {
    invoices_answered_list answered = {.invoice = 44, .by_md5 = 1};
    CHECK(test, held(UINT32_MAX, 0));
    ask_bench_checksum_of(300, answered.checksum);
    CHECK(test, ask_bench_list_read(INVOICES_ASK_GET, "{\"md5\":\"35424f5c697683909daab7c4d1deebf8\"}", &answered, NULL));
    CHECK(test, held(43, 0));
    answered.invoice = 0;
    CHECK(test, ask_bench_list_read(INVOICES_ASK_GET, "{\"md5\":\"35424f5c697683909daab7c4d1deebf8\"}", &answered, NULL));
}

static void t_a_corrupt_count_alone_never_answers_broken(ctest_t *test) {
    invoices_answered_list answered = {.invoice = 0, .by_md5 = 1};
    CHECK(test, held(0x80000000u, UINT32_MAX));
    ask_bench_invoices()->n_records = 0x80000000u;
    CHECK(test, ask_bench_files_read("{\"include_unreadable\":true}", 1, 0));
    for (uint32_t index = 0; index < INVOICES_CHECKSUM_BYTES; index++) answered.checksum[index] = 0xFE;
    CHECK(test, ask_bench_list_read(INVOICES_ASK_GET, "{\"md5\":\"FEFEFEFEFEFEFEFEFEFEFEFEFEFEFEFE\"}", &answered, NULL));
}

CTEST_SUITE("invoices_ask_stored",
            {"stored_counts_past_the_caps_reach_only_the_last_slot", t_stored_counts_past_the_caps_reach_only_the_last_slot},
            {"stored_counts_below_the_id_refuse_it", t_stored_counts_below_the_id_refuse_it},
            {"a_checksum_names_the_first_invoice_held_with_it", t_a_checksum_names_the_first_invoice_held_with_it},
            {"a_corrupt_count_alone_never_answers_broken", t_a_corrupt_count_alone_never_answers_broken})
