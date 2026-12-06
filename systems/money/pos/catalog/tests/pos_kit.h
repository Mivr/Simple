#ifndef SYSTEMS_MONEY_POS_CATALOG_TESTS_POS_KIT_H
#define SYSTEMS_MONEY_POS_CATALOG_TESTS_POS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { POS_KIT_CAP = 8192 };

typedef struct pos_kit_payload {
    unsigned char *bytes;
    uint32_t length;
} pos_kit_payload;

int64_t pos_kit_scalar_min(ev_scalar scalar);
int64_t pos_kit_scalar_max(ev_scalar scalar);
uint64_t pos_kit_tail_bytes(const ev_entry *entry, const unsigned char *bytes);
void pos_kit_baseline(const ev_entry *entry, pos_kit_payload *payload);
void pos_kit_set(pos_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
evcat_validity pos_kit_judge(const ev_entry *entry, const pos_kit_payload *payload);
bool pos_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length);
const ev_entry *pos_kit_own_entry(uint16_t index);
int pos_kit_edges(const ev_entry *entry);
uint16_t pos_kit_index(const ev_entry *entry, const char *name);
const ev_field *pos_kit_field(const ev_entry *entry, const char *name);
evcat_validity pos_kit_with(const ev_entry *entry, const char *name, int64_t value);

#endif
