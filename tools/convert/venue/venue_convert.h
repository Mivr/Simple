#ifndef TOOLS_CONVERT_VENUE_VENUE_CONVERT_H
#define TOOLS_CONVERT_VENUE_VENUE_CONVERT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/requests/requests.h"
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
    VENUE_CONVERT_PAYLOAD_BYTES = 6144,
    VENUE_CONVERT_REQUEST_FIELDS = 3,
    VENUE_CONVERT_REQUEST_QUEUE = 8,
    VENUE_CONVERT_REQUEST_BYTES = FEEDBACK_TITLE_MAX + FEEDBACK_BODY_MAX + FEEDBACK_COMMENT_MAX,
    VENUE_CONVERT_LINES = 12
};

typedef enum venue_convert_request_held {
    VENUE_CONVERT_REQUEST_NONE = 0,
    VENUE_CONVERT_REQUEST_OPENED,
    VENUE_CONVERT_REQUEST_EDITED,
    VENUE_CONVERT_REQUEST_COMMENTED
} venue_convert_request_held;

typedef enum venue_convert_held {
    VENUE_CONVERT_HELD_NONE = 0,
    VENUE_CONVERT_HELD_ADDED,
    VENUE_CONVERT_HELD_SET,
    VENUE_CONVERT_HELD_REQUESTED
} venue_convert_held;

typedef struct venue_convert_stage {
    uint8_t owner[RESERVATIONS_ID_BYTES];
    uint8_t owner_kind;
    uint8_t field;
    uint8_t reserved[2];
    textparts_state_t state;
    char text[VENUE_CONVERT_STAGE_BYTES];
} venue_convert_stage;

typedef struct venue_convert_companion {
    uint16_t kind;
    uint16_t bytes;
    unsigned char payload[VENUE_CONVERT_COMPANION_BYTES];
} venue_convert_companion;

typedef struct venue_convert_hold {
    venue_convert_held held;
    unsigned char record[CONVERT_OLD_PAYLOAD_BYTES];
    uint8_t complete;
    uint16_t lengths[VENUE_CONVERT_TEXT_FIELDS];
    char texts[VENUE_CONVERT_TEXTS_BYTES];
    uint16_t companion_count;
    venue_convert_companion companions[VENUE_CONVERT_COMPANIONS];
} venue_convert_hold;

typedef struct venue_convert_request {
    venue_convert_request_held held;
    uint8_t expects;
    uint8_t queued;
    uint8_t reserved[2];
    unsigned char record[CONVERT_OLD_PAYLOAD_BYTES];
    uint16_t declared[VENUE_CONVERT_REQUEST_FIELDS];
    textparts_state_t state[VENUE_CONVERT_REQUEST_FIELDS];
    feedback_rejected rejections[VENUE_CONVERT_REQUEST_QUEUE];
    char text[VENUE_CONVERT_REQUEST_BYTES];
} venue_convert_request;

typedef struct venue_convert_staging {
    uint8_t series[16];
    uint8_t total;
    uint8_t reserved;
    uint16_t have;
    unsigned char lines[VENUE_CONVERT_LINES][6];
    uint8_t reserved_tail[4];
} venue_convert_staging;

typedef struct venue_convert {
    venue_convert_hold hold;
    venue_convert_request request;
    venue_convert_staging staging;
    venue_convert_stage stage;
    requests_state feedback;
    venue_people_state people;
    resv_state reservations;
    _Alignas(8) unsigned char payload[VENUE_CONVERT_PAYLOAD_BYTES];
} venue_convert;

void venue_convert_reset(venue_convert *venue);
bool venue_convert_claims(uint16_t type);
convert_mapping venue_convert_mapping(venue_convert *venue);

#endif
