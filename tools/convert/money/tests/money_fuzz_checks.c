#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/convert/money/tests/money_fuzz_checks.h"
#include "tools/convert/money/tests/money_kit.h"

enum { FULL_ONE_IN = 8, REQUEST_SPREAD = 3 };

static const char POOL_SUFFIX[] = "_pool_bytes";

void convert_money_fuzz_require(bool holds) {
    if (!holds) abort();
}

bool fuzz_full_path(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * 16777619u;
    return (hash >> 13) % FULL_ONE_IN == 0;
}

static bool expected(convert_rc result) {
    return result == CONVERT_OK || result == CONVERT_MAPPING || result == CONVERT_UNMAPPED || result == CONVERT_RANGE ||
           result == CONVERT_LAYOUT || result == CONVERT_TIME;
}

static uint64_t capacity_of(const char *field) {
    if (strcmp(field, "ledger_pool_bytes") == 0) return LEDGER_SHARED_TEXT_POOL;
    if (strcmp(field, "reason_pool_bytes") == 0) return MONEY_BANK_REASON_POOL_BYTES;
    if (strcmp(field, "reason_set_pool_bytes") == 0) return PAYREQ_REASON_POOL_BYTES;
    return UINT64_MAX;
}

static bool pool_stop(const convert_report *report) {
    size_t length = report->field == NULL ? 0 : strlen(report->field);
    if (length < sizeof POOL_SUFFIX - 1u || strcmp(report->field + length - (sizeof POOL_SUFFIX - 1u), POOL_SUFFIX) != 0) {
        return false;
    }
    return report->in_tail && report->value > capacity_of(report->field);
}

void fuzz_check_result(convert_rc result, const convert_report *report, bool raw_used, bool must_stop) {
    convert_money_fuzz_require(expected(result));
    if (result == CONVERT_MAPPING && report->field != NULL && capacity_of(report->field) != UINT64_MAX) {
        convert_money_fuzz_require(pool_stop(report));
    }
    if (raw_used) return;
    if (must_stop) {
        convert_money_fuzz_require(result == CONVERT_MAPPING);
        return;
    }
    convert_money_fuzz_require(result == CONVERT_OK || (result == CONVERT_MAPPING && pool_stop(report)));
}

void fuzz_check_pools(bool raw_used) {
    convert_money_fuzz_require(convert_money_kit_money.ledger.ledger.pool_used <= LEDGER_SHARED_TEXT_POOL);
    convert_money_fuzz_require(convert_money_kit_money.bank.bank.reasons_used <= MONEY_BANK_REASON_POOL_BYTES);
    convert_money_fuzz_require(convert_money_kit_money.reasons.reasons.used <= PAYREQ_REASON_POOL_BYTES);
    if (raw_used) return;
    convert_money_fuzz_require(convert_money_kit_money.ledger.ledger.n_texts_refused == 0);
    convert_money_fuzz_require(convert_money_kit_money.bank.bank.n_reason_refused == 0);
    convert_money_fuzz_require(convert_money_kit_money.reasons.reasons.n_refused == 0);
}

static bool letters(const unsigned char *bytes, uint32_t length, uint32_t owner, char base) {
    for (uint32_t index = 0; index < length; index++) {
        if (bytes[index] != (unsigned char)(base + (char)((owner + index) % FUZZ_LETTERS))) return false;
    }
    return true;
}

static void check_entry(const kit_record *record, const uint16_t *declared, uint32_t entries, bool raw_used) {
    money_ledger_entry_added event;
    const unsigned char *tail = record->copy + sizeof event;
    memcpy(&event, record->copy, sizeof event);
    convert_money_fuzz_require(record->bytes == sizeof event + event.counterparty_bytes + event.note_bytes);
    convert_money_fuzz_require(event.text_missing == 0 || event.note_bytes == 0);
    if (raw_used || event.entry == 0 || event.entry > entries) return;
    convert_money_fuzz_require(letters(tail, event.counterparty_bytes, event.entry, 'A'));
    convert_money_fuzz_require(letters(tail + event.counterparty_bytes, event.note_bytes, event.entry, 'a'));
    convert_money_fuzz_require(event.text_missing == (declared[event.entry] != event.note_bytes ? 1 : 0));
    convert_money_fuzz_require(event.text_missing != 0 || event.note_bytes == declared[event.entry]);
}

static void check_count(const kit_record *record, bool raw_used) {
    money_ledger_count_recorded event;
    memcpy(&event, record->copy, sizeof event);
    convert_money_fuzz_require(record->bytes == sizeof event + event.note_bytes);
    convert_money_fuzz_require(event.text_missing == 0 || event.note_bytes == 0);
    if (!raw_used) convert_money_fuzz_require(letters(record->copy + sizeof event, event.note_bytes, event.count, 'a'));
}

static void check_void(const kit_record *record, bool raw_used) {
    money_ledger_entry_voided event;
    memcpy(&event, record->copy, sizeof event);
    convert_money_fuzz_require(record->bytes == sizeof event + event.reason_bytes);
    if (!raw_used) convert_money_fuzz_require(letters(record->copy + sizeof event, event.reason_bytes, event.entry, 'a'));
}

static void check_request(const kit_record *record, bool raw_used) {
    bank_payreq_added event;
    memcpy(&event, record->copy, sizeof event);
    convert_money_fuzz_require(record->bytes == sizeof event + event.reason_len);
    convert_money_fuzz_require(event.text_missing == (event.reason_len == 0 ? 1 : 0));
    if (!raw_used) convert_money_fuzz_require(letters(record->copy + sizeof event, event.reason_len, event.request * REQUEST_SPREAD, 'a'));
}

static void check_reason(const kit_record *record, bool raw_used) {
    bank_payreq_reason_set event;
    memcpy(&event, record->copy, sizeof event);
    convert_money_fuzz_require(record->bytes == sizeof event + event.text_bytes);
    if (!raw_used) convert_money_fuzz_require(letters(record->copy + sizeof event, event.text_bytes, event.request * REQUEST_SPREAD, 'a'));
}

static void check_one(const kit_record *record, const uint16_t *declared, uint32_t entries, bool raw_used) {
    if (record->type != RAWFILE_EVENT || record->system != KIT_MONEY + 1u) return;
    if (record->head.kind == MONEY_LEDGER_ENTRY_ADDED) check_entry(record, declared, entries, raw_used);
    if (record->head.kind == MONEY_LEDGER_COUNT_RECORDED) check_count(record, raw_used);
    if (record->head.kind == MONEY_LEDGER_ENTRY_VOIDED) check_void(record, raw_used);
    if (record->head.kind == BANK_PAYREQ_ADDED) check_request(record, raw_used);
    if (record->head.kind == BANK_PAYREQ_REASON_SET) check_reason(record, raw_used);
}

void fuzz_check_records(const uint16_t *declared, uint32_t entries, bool raw_used) {
    for (uint32_t index = 0; index < KIT_RECORDS; index++) check_one(&convert_money_kit_records[index], declared, entries, raw_used);
}
