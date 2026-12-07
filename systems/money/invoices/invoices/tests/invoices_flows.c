#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_bench.h"

uint16_t invoices_bench_kind(uint32_t index) {
    static bench_record record;
    return invoices_bench_output_at(index, &record) ? record.kind : EV_NO_KIND;
}

bool invoices_bench_find(uint16_t kind, uint32_t nth, bench_record *record) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < invoices_bench_outputs(); index++) {
        if (!invoices_bench_output_at(index, record) || record->kind != kind) continue;
        if (seen == nth) return true;
        seen++;
    }
    memset(record, 0, sizeof *record);
    return false;
}

uint32_t bench_count_of(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < invoices_bench_outputs(); index++) {
        if (invoices_bench_kind(index) == kind) count++;
    }
    return count;
}

invoices_answered_files bench_files_answer(void) {
    static bench_record record;
    invoices_answered_files answer;
    memset(&answer, 0, sizeof answer);
    if (invoices_bench_find(INVOICES_ANSWERED_FILES, 0, &record)) memcpy(&answer, record.bytes, sizeof answer);
    return answer;
}

invoices_answered_list bench_list_answer(void) {
    static bench_record record;
    invoices_answered_list answer;
    memset(&answer, 0, sizeof answer);
    if (invoices_bench_find(INVOICES_ANSWERED_LIST, 0, &record)) memcpy(&answer, record.bytes, sizeof answer);
    return answer;
}

invoices_rejected invoices_bench_rejected(void) {
    static bench_record record;
    invoices_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    if (invoices_bench_find(INVOICES_REJECTED, 0, &record)) memcpy(&rejected, record.bytes, sizeof rejected);
    return rejected;
}

uint8_t bench_refusal(void) {
    return invoices_bench_rejected().reason;
}

uint8_t invoices_bench_result(void) {
    if (bench_count_of(INVOICES_ANSWERED_FILES) > 0u) return bench_files_answer().result;
    return bench_list_answer().result;
}

uint32_t invoices_bench_add_file(uint32_t number) {
    bench_file file = bench_file_of(number);
    invoices_answered_files answer;
    if (bench_send_file(&file) != EVTEST_OK) return 0;
    answer = bench_files_answer();
    return answer.result == INVOICES_RESULT_DONE ? answer.invoice : 0u;
}

uint32_t bench_add_read(uint32_t number) {
    uint32_t invoice = invoices_bench_add_file(number);
    bench_reading reading = bench_read_of(invoice);
    if (invoice == 0u || bench_send_reading(&reading) != EVTEST_OK) return 0;
    return bench_files_answer().result == INVOICES_RESULT_DONE ? invoice : 0u;
}

uint32_t bench_ledger_entry(uint8_t direction, uint8_t flags) {
    money_ledger_shared_ledger *ledger = bench_ledger_image();
    uint32_t entry = ledger->n_entries;
    if (entry >= LEDGER_SHARED_ENTRIES_CAP) return 0;
    ledger->entries[entry] = (money_ledger_shared_record){.night = BENCH_DAY, .amount_cents = 12000, .recorded_by = BENCH_PERSON,
                                                          .direction = direction, .flags = flags};
    ledger->n_entries = entry + 1u;
    return bench_push() ? entry + 1u : 0u;
}

uint32_t bench_bank_request(uint8_t status) {
    money_bank_bank *bank = bench_bank_image();
    uint32_t request = bank->n_requests;
    if (request >= MONEY_BANK_REQUESTS_CAP) return 0;
    bank->request[request] = (money_bank_request){.requested_by = BENCH_PERSON, .amount_cents = 12000, .status = status};
    bank->n_requests = request + 1u;
    return bench_push() ? request + 1u : 0u;
}
