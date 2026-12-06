#ifndef SYSTEMS_VENUE_RESERVATIONS_CATALOG_TESTS_RESERVATIONS_KIT_H
#define SYSTEMS_VENUE_RESERVATIONS_CATALOG_TESTS_RESERVATIONS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { RESERVATIONS_KIT_CAP = 8192 };

typedef struct reservations_kit_payload {
    unsigned char *bytes;
    uint32_t length;
} reservations_kit_payload;

int64_t reservations_kit_scalar_min(ev_scalar scalar);
int64_t reservations_kit_scalar_max(ev_scalar scalar);
uint64_t reservations_kit_tail_sum(const ev_entry *entry, const unsigned char *bytes);
void reservations_kit_baseline(const ev_entry *entry, reservations_kit_payload *payload);
void reservations_kit_set(reservations_kit_payload *payload, const ev_entry *entry, uint16_t index, int64_t value);
evcat_validity reservations_kit_judge(const ev_entry *entry, const reservations_kit_payload *payload);
bool reservations_kit_model_valid(const ev_entry *entry, const unsigned char *bytes, uint32_t length);
const ev_entry *reservations_kit_own_entry(uint16_t index);
int reservations_kit_edges(const ev_entry *entry);
uint16_t reservations_kit_index(const ev_entry *entry, const char *name);
evcat_validity reservations_kit_with(const ev_entry *entry, const char *name, int64_t value);
const ev_field *reservations_kit_field(const ev_entry *entry, const char *name);

#endif
