#ifndef SYSTEMS_MONEY_INVOICES_CATALOG_TESTS_INVOICES_KIT_H
#define SYSTEMS_MONEY_INVOICES_CATALOG_TESTS_INVOICES_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { INVOICES_KIT_CAP = 8192 };

typedef struct invoices_kit_payload {
    unsigned char *bytes;
    uint32_t length;
} invoices_kit_payload;

int64_t invoices_kit_scalar_min(ev_scalar scalar);
int64_t invoices_kit_scalar_max(ev_scalar scalar);
uint64_t invoices_kit_tail_bytes(const ev_entry *entry, const unsigned char *bytes);
void invoices_kit_baseline(const ev_entry *entry, invoices_kit_payload *payload);
void invoices_kit_set(invoices_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
void invoices_kit_set_records(invoices_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
evcat_validity invoices_kit_judge(const ev_entry *entry, const invoices_kit_payload *payload);
bool invoices_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length);
const ev_entry *invoices_kit_own_entry(uint16_t index);
int invoices_kit_edges(const ev_entry *entry);
int invoices_kit_record_edges(const ev_entry *entry);
uint16_t invoices_kit_index(const ev_field *fields, uint16_t count, const char *name);
const ev_field *invoices_kit_field(const ev_entry *entry, const char *name);
evcat_validity invoices_kit_with(const ev_entry *entry, const char *name, int64_t value);
evcat_validity invoices_kit_with_records(const ev_entry *entry, const char *name, int64_t value);

#endif
