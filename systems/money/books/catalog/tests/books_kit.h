#ifndef SYSTEMS_MONEY_BOOKS_CATALOG_TESTS_BOOKS_KIT_H
#define SYSTEMS_MONEY_BOOKS_CATALOG_TESTS_BOOKS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { BOOKS_KIT_CAP = 20480 };

typedef struct books_kit_payload {
    unsigned char *bytes;
    uint32_t length;
} books_kit_payload;

int64_t books_kit_scalar_min(ev_scalar scalar);
int64_t books_kit_scalar_max(ev_scalar scalar);
uint64_t books_kit_tail_bytes(const ev_entry *entry, const unsigned char *bytes);
void books_kit_baseline(const ev_entry *entry, books_kit_payload *payload);
void books_kit_set(books_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
void books_kit_set_records(books_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
evcat_validity books_kit_judge(const ev_entry *entry, const books_kit_payload *payload);
bool books_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length);
const ev_entry *books_kit_own_entry(uint16_t index);
int books_kit_edges(const ev_entry *entry);
int books_kit_record_edges(const ev_entry *entry);
uint16_t books_kit_index(const ev_field *fields, uint16_t count, const char *name);
const ev_field *books_kit_field(const ev_entry *entry, const char *name);
evcat_validity books_kit_with(const ev_entry *entry, const char *name, int64_t value);
evcat_validity books_kit_with_records(const ev_entry *entry, const char *name, int64_t value);

#endif
