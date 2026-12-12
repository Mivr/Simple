#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_SRC_LABOURWATCH_INNER_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_SRC_LABOURWATCH_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/labourwatch/src/labourwatch_glue.h"

enum { LABOURWATCH_TITLE_MAX = NOTIFY_TITLE_MAX, LABOURWATCH_MICROSECONDS = 1000000 };

typedef enum {
    LABOURWATCH_SCENE_NONE = 0,
    LABOURWATCH_SCENE_UNKNOWN,
    LABOURWATCH_SCENE_OPEN
} labourwatch_scene_state;

typedef struct labourwatch_scene {
    const labourwatch_raises *raises;
    const venue_money_money *money;
    shifts_reader reader;
    contracts_world world;
    int64_t now_s;
    int32_t today;
    int32_t tonight;
} labourwatch_scene;

typedef struct labourwatch_title {
    char text[LABOURWATCH_TITLE_MAX];
    uint32_t len;
} labourwatch_title;

typedef struct labourwatch_plan {
    labourwatch_pair pair;
    int32_t night;
    labourwatch_title title;
} labourwatch_plan;

bool labourwatch_pair_of(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES], labourwatch_pair *pair);
bool labourwatch_pair_free(const labourwatch_raises *raises, const labourwatch_pair *pair);
bool labourwatch_pending_room(const labourwatch_raises *raises);
const labourwatch_pending *labourwatch_pending_by_seq(const labourwatch_raises *raises, uint64_t seq);

labourwatch_world labourwatch_world_of(const ev_view *view);
labourwatch_scene_state labourwatch_scene_of(const labourwatch_world *world, int64_t time_us,
                                             labourwatch_scene *scene);
bool labourwatch_next_raise(const labourwatch_scene *scene, labourwatch_plan *plan);
labourwatch_raises *labourwatch_book_after(ev_out *out, const labourwatch_raises *raises);
void labourwatch_post_step(const ev_view *view, const ev_head *head, const labourwatch_raises *after, ev_out *out);
void labourwatch_post_lifted(const ev_view *view, ev_out *out);
void labourwatch_title_add(labourwatch_title *title, const char *text, uint32_t len);
void labourwatch_title_number(labourwatch_title *title, uint32_t number);
void labourwatch_title_day(labourwatch_title *title, int32_t day);
void labourwatch_title_month(labourwatch_title *title, int32_t month_day);
notify_raise labourwatch_raise_of(const labourwatch_plan *plan);
void labourwatch_raise(ev_out *out, const labourwatch_plan *plan);

#endif
