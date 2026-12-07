#ifndef SYSTEMS_MONEY_BANK_CATALOG_TESTS_BANK_KIT_H
#define SYSTEMS_MONEY_BANK_CATALOG_TESTS_BANK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { BANK_KIT_CAP = 8192 };

typedef struct bank_kit_payload {
    unsigned char *bytes;
    uint32_t length;
} bank_kit_payload;

int64_t bank_kit_scalar_min(ev_scalar scalar);
int64_t bank_kit_scalar_max(ev_scalar scalar);
uint64_t bank_kit_tail_bytes(const ev_entry *entry, const unsigned char *bytes);
void bank_kit_baseline(const ev_entry *entry, bank_kit_payload *payload);
void bank_kit_set(bank_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
void bank_kit_set_records(bank_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
evcat_validity bank_kit_judge(const ev_entry *entry, const bank_kit_payload *payload);
bool bank_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length);
const ev_entry *bank_kit_own_entry(uint16_t index);
int bank_kit_edges(const ev_entry *entry);
int bank_kit_record_edges(const ev_entry *entry);
uint16_t bank_kit_index(const ev_field *fields, uint16_t count, const char *name);
const ev_field *bank_kit_field(const ev_entry *entry, const char *name);
evcat_validity bank_kit_with(const ev_entry *entry, const char *name, int64_t value);
evcat_validity bank_kit_with_records(const ev_entry *entry, const char *name, int64_t value);

#endif
