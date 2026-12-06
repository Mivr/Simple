#ifndef TOOLS_CONVERT_VENUE_TESTS_VENUE_RESV_KIT_H
#define TOOLS_CONVERT_VENUE_TESTS_VENUE_RESV_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/reservations/resv/resv.h"
#include "tools/convert/venue/old/old_reservations.h"
#include "tools/convert/venue/tests/venue_kit.h"

enum { RESV_KIT_CREATED = 1767000000, RESV_KIT_AT = 1767100000, RESV_KIT_CHANGE = 7 };

typedef struct resv_kit_part {
    uint8_t field;
    uint8_t part;
    uint8_t parts;
    const char *text;
} resv_kit_part;

void resv_kit_core(old_resv_core_t *core, uint8_t seed, uint8_t texts);
void resv_kit_request(old_resv_request_t *request, uint8_t seed, uint8_t texts);
void resv_kit_set(uint8_t seed, uint8_t texts);
void resv_kit_requested(uint32_t corr, uint8_t seed, uint8_t texts);
void resv_kit_part_of(uint16_t type, uint32_t corr, const uint8_t *owner, const resv_kit_part *part);
void resv_kit_text(uint8_t seed, uint8_t field, const char *text);
void resv_kit_owner(uint8_t *owner, uint8_t seed);
void resv_kit_change_owner(uint8_t *owner, uint32_t change);
bool resv_kit_converted(void);
const resv_book *resv_kit_book(void);
uint16_t resv_kit_length(int index, uint8_t field);

#endif
