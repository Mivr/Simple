#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_SRC_MONEY_INVOICES_PART_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_SRC_MONEY_INVOICES_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

typedef struct money_invoices_cursor {
    const unsigned char *bytes;
    uint32_t left;
} money_invoices_cursor;

typedef struct money_invoices_given_code {
    uint8_t field;
    uint8_t length;
    const char *text;
} money_invoices_given_code;

typedef struct money_invoices_lengths {
    uint16_t supplier;
    uint16_t number;
    uint16_t vat_no;
    uint16_t note;
} money_invoices_lengths;

money_invoices_record *money_invoices_record_at(money_invoices_slice *slice, uint32_t invoice);
void money_invoices_count_rejected(money_invoices_slice *slice);
uint16_t money_invoices_bit(uint8_t field);
uint16_t money_invoices_given_missing(uint8_t given);
uint8_t money_invoices_slot_of(uint8_t field);
uint32_t money_invoices_slot_limit(uint8_t slot);
uint32_t money_invoices_used(const money_invoices_slice *slice);
uint32_t money_invoices_pool_free(const money_invoices_slice *slice);
int64_t money_invoices_seconds_of(int64_t time_us);

ev_bytes money_invoices_take(money_invoices_cursor *cursor, uint32_t length);
uint16_t money_invoices_put_text(money_invoices_slice *slice, money_invoices_record *record, uint8_t slot, ev_bytes text);
void money_invoices_set_missing(money_invoices_record *record, uint16_t scope, uint16_t bits);
uint16_t money_invoices_store_code(money_invoices_slice *slice, money_invoices_record *record, const money_invoices_given_code *code);
bool money_invoices_code_shape(uint8_t field, const char *text, size_t length);
core_str_t money_invoices_stored_code(const money_invoices_slice *slice, const money_invoices_record *record, uint8_t field);

#endif
