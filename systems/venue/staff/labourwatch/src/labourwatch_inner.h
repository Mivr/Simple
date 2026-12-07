#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_SRC_LABOURWATCH_INNER_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_SRC_LABOURWATCH_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/labourwatch/src/labourwatch_glue.h"

enum { LABOURWATCH_TITLE_MAX = NOTIFY_TITLE_MAX, LABOURWATCH_MICROSECONDS = 1000000 };

typedef struct labourwatch_scene {
    const labourwatch_raises *raises;
    const venue_money_money *money;
    shifts_reader reader;
    contracts_world world;
    int32_t today;
    int32_t tonight;
} labourwatch_scene;

typedef struct labourwatch_title {
    char text[LABOURWATCH_TITLE_MAX];
    uint32_t len;
} labourwatch_title;

bool labourwatch_pair_of(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES], labourwatch_pair *pair);
bool labourwatch_pair_free(const labourwatch_raises *raises, const labourwatch_pair *pair);
bool labourwatch_pending_room(const labourwatch_raises *raises);
const labourwatch_pending *labourwatch_pending_by_seq(const labourwatch_raises *raises, uint64_t seq);

bool labourwatch_open_scene(const ev_view *view, const ev_head *head, labourwatch_scene *scene);
void labourwatch_title_add(labourwatch_title *title, const char *text, uint32_t len);
void labourwatch_title_number(labourwatch_title *title, uint32_t number);
void labourwatch_title_day(labourwatch_title *title, int32_t day);
void labourwatch_title_month(labourwatch_title *title, int32_t month_day);
void labourwatch_raise(ev_out *out, const labourwatch_pair *pair, int32_t night, const labourwatch_title *title);

#endif
