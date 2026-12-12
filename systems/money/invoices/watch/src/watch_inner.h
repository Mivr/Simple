#ifndef SYSTEMS_MONEY_INVOICES_WATCH_SRC_WATCH_INNER_H
#define SYSTEMS_MONEY_INVOICES_WATCH_SRC_WATCH_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/watch/src/watch_glue.h"

enum { WATCH_MICROSECONDS = 1000000, WATCH_WORD_BITS = 64 };

typedef enum { WATCH_SCENE_NONE = 0, WATCH_SCENE_UNKNOWN = 1, WATCH_SCENE_OPEN = 2 } watch_scene_state;

typedef struct watch_scene {
    const watch_raises *raises;
    const money_invoices_slice *invoices;
    const money_bank_bank *bank;
    const money_ledger_shared_ledger *ledger;
    int64_t now_s;
    int32_t today;
} watch_scene;

typedef struct watch_plan {
    notify_raise raise;
    char title[NOTIFY_TITLE_MAX];
} watch_plan;

bool watch_invoice_valid(uint32_t invoice);
void watch_subject_put(uint8_t subject[INVOICES_SUBJECT_BYTES], uint32_t invoice);
bool watch_subject_get(const uint8_t subject[INVOICES_SUBJECT_BYTES], uint32_t *invoice);
watch_scene_state watch_now_s(int64_t time_us, int64_t *now_s);

bool watch_free(const watch_raises *raises, uint32_t invoice);
bool watch_pending_room(const watch_raises *raises);
const watch_pending *watch_pending_by_seq(const watch_raises *raises, uint64_t seq);

bool watch_unpaid(const watch_scene *scene, uint32_t invoice);
bool watch_plan_unpaid(const money_invoices_slice *invoices, uint32_t invoice, watch_plan *plan);
void watch_raise(ev_out *out, const watch_plan *plan);

watch_world watch_world_of(const ev_view *view);
watch_scene_state watch_scene_of(const watch_world *world, int64_t time_us, watch_scene *scene);
bool watch_next_raise(const watch_scene *scene, watch_plan *plan);
watch_raises *watch_book_after(ev_out *out, const watch_raises *raises);
void watch_post_step(const ev_view *view, const ev_head *head, const watch_raises *after, ev_out *out);
void watch_post_lifted(const ev_view *view, ev_out *out);

#endif
