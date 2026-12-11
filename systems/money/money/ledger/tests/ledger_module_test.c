#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ledger/tests/ledger_bench.h"

static void t_the_reasons_and_limits_have_their_contract_values(ctest_t *test) {
    CHECK_EQ_U64(test, LEDGER_REASON_BAD_FIELD, 1);
    CHECK_EQ_U64(test, LEDGER_REASON_FULL, 12);
    CHECK_EQ_U64(test, LEDGER_REASON_TEXTS_FULL, 13);
    CHECK_EQ_U64(test, LEDGER_REASON_TEXT_DONE, MONEY_LEDGER_REJECT_TEXT_DONE);
    CHECK_EQ_U64(test, LEDGER_SHARED_TEXT_POOL, 1048576);
    CHECK_EQ_U64(test, LEDGER_SHARED_ENTRIES_CAP, 6144);
    CHECK_EQ_U64(test, LEDGER_SHARED_COUNTS_CAP, 512);
    CHECK_EQ_U64(test, LEDGER_SHARED_VOIDS_CAP, 512);
    CHECK_EQ_U64(test, LEDGER_UTC_OFFSET_S, 7200);
    CHECK_EQ_U64(test, MONEY_LEDGER_COMMAND_ADD_ENTRY, 1);
    CHECK_EQ_U64(test, MONEY_LEDGER_COMMAND_VOID_ENTRY, 3);
    CHECK_EQ_U64(test, MONEY_LEDGER_COMMAND_RECORD_COUNT, 4);
}

static void t_the_descriptor_names_what_it_handles_and_reads(ctest_t *test) {
    CHECK_EQ_STR(test, ledger_module.name, "money.ledger");
    CHECK_EQ_U64(test, ledger_module.state_bytes, 0);
    CHECK_EQ_U64(test, ledger_module.selector_count, 0);
    CHECK_EQ_U64(test, ledger_module.handler_count, 3);
    CHECK_EQ_U64(test, ledger_module.handlers[0].kind, MONEY_LEDGER_ADD);
    CHECK_EQ_U64(test, ledger_module.handlers[0].least, MONEY_LEDGER_ADD_BYTES);
    CHECK_EQ_U64(test, ledger_module.handlers[1].kind, MONEY_LEDGER_VOID);
    CHECK_EQ_U64(test, ledger_module.handlers[1].least, MONEY_LEDGER_VOID_BYTES);
    CHECK_EQ_U64(test, ledger_module.handlers[2].kind, MONEY_LEDGER_COUNT);
    CHECK_EQ_U64(test, ledger_module.handlers[2].least, MONEY_LEDGER_COUNT_BYTES);
    CHECK_EQ_U64(test, ledger_module.read_count, 1);
    CHECK_EQ_STR(test, ledger_module.reads[0].selector, "money.ledger_shared");
    CHECK_EQ_U64(test, ledger_module.reads[0].bytes, LEDGER_SHARED_STATE_BYTES);
}

static bool emits_are(const ev_handler *handler, const uint16_t *kinds, uint32_t count) {
    if (handler->emit_count != count) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (handler->emits[index].kind != kinds[index] || handler->emits[index].most != 1u) return false;
    }
    return true;
}

static void t_each_handler_emits_at_most_one_of_each_kind(ctest_t *test) {
    static const uint16_t add[] = {MONEY_LEDGER_ENTRY_ADDED, MONEY_LEDGER_REJECTED, MONEY_ANSWERED_CASH_WRITE};
    static const uint16_t voiding[] = {MONEY_LEDGER_ENTRY_VOIDED, MONEY_LEDGER_REJECTED, MONEY_ANSWERED_CASH_WRITE};
    static const uint16_t count[] = {MONEY_LEDGER_COUNT_RECORDED, MONEY_LEDGER_ENTRY_ADDED, MONEY_LEDGER_REJECTED,
                                     MONEY_ANSWERED_CASH_WRITE};
    CHECK(test, emits_are(&ledger_module.handlers[0], add, 3));
    CHECK(test, emits_are(&ledger_module.handlers[1], voiding, 3));
    CHECK(test, emits_are(&ledger_module.handlers[2], count, 4));
}

static void t_the_module_wires_into_its_subsystem(ctest_t *test) {
    CHECK(test, bench_open());
    CHECK(test, bench_ledger() != NULL);
    CHECK_EQ_U64(test, bench_ledger()->n_entries, 0);
    CHECK_EQ_U64(test, bench_add_cash(LEDGER_SHARED_IN, 100, BENCH_NIGHT), 1);
}

CTEST_SUITE("ledger_module",
    {"the_reasons_and_limits_have_their_contract_values", t_the_reasons_and_limits_have_their_contract_values},
    {"the_descriptor_names_what_it_handles_and_reads", t_the_descriptor_names_what_it_handles_and_reads},
    {"each_handler_emits_at_most_one_of_each_kind", t_each_handler_emits_at_most_one_of_each_kind},
    {"the_module_wires_into_its_subsystem", t_the_module_wires_into_its_subsystem})
