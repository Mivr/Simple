#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHANGE_SRC_MONTHCHANGE_INNER_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHANGE_SRC_MONTHCHANGE_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/monthchange/src/monthchange_glue.h"

enum { MONTHCHANGE_MICROSECONDS = 1000000, MONTHCHANGE_WORD_BITS = 64, MONTHCHANGE_CLOSES_AT = 4 };

typedef struct monthchange_key {
    int32_t month;
    uint8_t closes;
    uint8_t reserved[3];
} monthchange_key;

typedef struct monthchange_plan {
    notify_raise raise;
    char title[NOTIFY_TITLE_MAX];
} monthchange_plan;

typedef enum { MONTHCHANGE_SCENE_NONE = 0, MONTHCHANGE_SCENE_UNKNOWN, MONTHCHANGE_SCENE_OPEN } monthchange_scene_state;

typedef struct monthchange_scene {
    monthchange_world world;
    int64_t now_s;
    int32_t month;
} monthchange_scene;

bool monthchange_subject_of(const uint8_t subject[BOOKS_SUBJECT_BYTES], monthchange_key *key);
void monthchange_subject_put(uint8_t subject[BOOKS_SUBJECT_BYTES], monthchange_key key);
bool monthchange_pending_room(const monthchange_raises *raises);
const monthchange_pending *monthchange_pending_by_seq(const monthchange_raises *raises, uint64_t seq);

monthchange_world monthchange_world_of(const ev_view *view);
monthchange_scene_state monthchange_scene_of(const monthchange_world *world, int64_t time_us, monthchange_scene *scene);
bool monthchange_next_raise(const monthchange_scene *scene, monthchange_plan *plan);
bool monthchange_window_closed(const monthend_months *months, int32_t month);
void monthchange_raise(ev_out *out, const monthchange_plan *plan);
monthchange_raises *monthchange_book_after(ev_out *out, const monthchange_raises *raises);
void monthchange_post_step(const ev_view *view, const ev_head *head, const monthchange_raises *after, ev_out *out);
void monthchange_post_lifted(const ev_view *view, const ev_head *head, ev_out *out);

#endif
