#ifndef TOOLS_CONVERT_VENUE_VENUE_CONVERT_H
#define TOOLS_CONVERT_VENUE_VENUE_CONVERT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "tools/convert/frame/convert.h"

enum {
    VENUE_CONVERT_SYSTEM = 0,
    VENUE_CONVERT_TEXT_FIELDS = 5,
    VENUE_CONVERT_TEXTS_BYTES = RESERVATIONS_TEXTS_TAIL_MAX,
    VENUE_CONVERT_STAGE_BYTES = RESERVATIONS_NOTES_MAX,
    VENUE_CONVERT_COMPANIONS = 8,
    VENUE_CONVERT_COMPANION_BYTES = 32,
    VENUE_CONVERT_PAYLOAD_BYTES = 1536
};

typedef enum {
    VENUE_CONVERT_HELD_NONE = 0,
    VENUE_CONVERT_HELD_ADDED,
    VENUE_CONVERT_HELD_SET,
    VENUE_CONVERT_HELD_REQUESTED
} venue_convert_held;

typedef struct {
    uint8_t owner[RESERVATIONS_ID_BYTES];
    uint8_t owner_kind;
    uint8_t field;
    uint8_t reserved[2];
    textparts_state_t state;
    char text[VENUE_CONVERT_STAGE_BYTES];
} venue_convert_stage;

typedef struct {
    uint16_t kind;
    uint16_t bytes;
    unsigned char payload[VENUE_CONVERT_COMPANION_BYTES];
} venue_convert_companion;

typedef struct {
    venue_convert_held held;
    unsigned char record[CONVERT_OLD_PAYLOAD_BYTES];
    uint8_t complete;
    uint16_t lengths[VENUE_CONVERT_TEXT_FIELDS];
    char texts[VENUE_CONVERT_TEXTS_BYTES];
    uint16_t companion_count;
    venue_convert_companion companions[VENUE_CONVERT_COMPANIONS];
} venue_convert_hold;

typedef struct {
    venue_convert_hold hold;
    venue_convert_stage stage;
    venue_people_state people;
    resv_state reservations;
    _Alignas(8) unsigned char payload[VENUE_CONVERT_PAYLOAD_BYTES];
} venue_convert;

void venue_convert_reset(venue_convert *venue);
bool venue_convert_claims(uint16_t type);
convert_mapping venue_convert_mapping(venue_convert *venue);

#endif
