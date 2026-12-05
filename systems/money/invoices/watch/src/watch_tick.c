#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/watch/src/watch_inner.h"

static bool scene_of(const ev_view *view, const ev_head *head, watch_scene *scene) {
    int64_t now_s = 0;
    scene->raises = watch_read_raises(view);
    scene->invoices = watch_read_invoices(view);
    scene->bank = watch_read_bank(view);
    scene->ledger = watch_read_ledger(view);
    scene->today = 0;
    if (scene->raises == NULL || scene->invoices == NULL || scene->bank == NULL || scene->ledger == NULL) return false;
    if (!watch_pending_room(scene->raises) || !watch_now_s(head, &now_s)) return false;
    scene->today = eutime_local_day(now_s, WATCH_UTC_OFFSET_S);
    return true;
}

void watch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    watch_scene scene;
    uint32_t used;
    (void)event;
    if (!scene_of(view, head, &scene)) return;
    used = money_invoices_count(scene.invoices);
    for (uint32_t invoice = 1; invoice <= used; invoice++) {
        if (!watch_unpaid(&scene, invoice)) continue;
        watch_raise_unpaid(out, scene.invoices, invoice);
        return;
    }
}

void watch_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const watch_raises *raises = watch_read_raises(view);
    const watch_pending *pending;
    invoices_raise_refused refused;
    (void)head;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    pending = watch_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return;
    memset(&refused, 0, sizeof refused);
    refused.kind = INVOICES_NOTIFY_UNPAID;
    watch_subject_put(refused.subject, pending->invoice);
    (void)watch_emit_raise_refused(out, &refused);
}
