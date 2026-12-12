#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/watch/src/watch_inner.h"

watch_world watch_world_of(const ev_view *view) {
    watch_world world = {.raises = watch_read_raises(view), .invoices = watch_read_invoices(view),
                         .bank = watch_read_bank(view), .ledger = watch_read_ledger(view)};
    return world;
}

watch_scene_state watch_scene_of(const watch_world *world, int64_t time_us, watch_scene *scene) {
    watch_scene_state state;
    memset(scene, 0, sizeof *scene);
    scene->raises = world->raises;
    scene->invoices = world->invoices;
    scene->bank = world->bank;
    scene->ledger = world->ledger;
    if (world->raises == NULL || world->invoices == NULL || world->bank == NULL || world->ledger == NULL) {
        return WATCH_SCENE_NONE;
    }
    if (!watch_pending_room(world->raises)) return WATCH_SCENE_NONE;
    state = watch_now_s(time_us, &scene->now_s);
    if (state == WATCH_SCENE_OPEN) scene->today = eutime_local_day(scene->now_s, WATCH_UTC_OFFSET_S);
    return state;
}

bool watch_next_raise(const watch_scene *scene, watch_plan *plan) {
    uint32_t used = money_invoices_count(scene->invoices);
    for (uint32_t invoice = 1; invoice <= used; invoice++) {
        if (watch_unpaid(scene, invoice)) return watch_plan_unpaid(scene->invoices, invoice, plan);
    }
    return false;
}

static bool answer_refusal(const ev_view *view, const ev_step_refused *event, invoices_raise_refused *refused) {
    const watch_raises *raises = watch_read_raises(view);
    const watch_pending *pending;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return false;
    pending = watch_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return false;
    memset(refused, 0, sizeof *refused);
    refused->kind = INVOICES_NOTIFY_UNPAID;
    watch_subject_put(refused->subject, pending->invoice);
    return true;
}

void watch_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    invoices_raise_refused refused;
    watch_raises *after;
    if (!answer_refusal(view, event, &refused)) return;
    (void)watch_emit_raise_refused(out, &refused);
    after = watch_book_after(out, watch_read_raises(view));
    if (after != NULL) watch_raises_on_raise_refused(after, head, &refused);
    watch_post_step(view, head, after, out);
}
