#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

typedef struct {
    const payreq_raises *raises;
    const money_bank_bank *bank;
    const money_sales_shared_sales *sales;
    int64_t now_s;
} payreq_scene;

static bool scene_of(const ev_view *view, const ev_head *head, payreq_scene *scene) {
    scene->raises = payreq_read_raises(view);
    scene->bank = payreq_read_bank(view);
    scene->sales = payreq_read_sales(view);
    scene->now_s = 0;
    if (scene->raises == NULL || scene->bank == NULL || !payreq_pending_room(scene->raises)) return false;
    if (!payreq_now_s(head, &scene->now_s)) return false;
    return scene->now_s <= (int64_t)UINT32_MAX;
}

static bool watch_overdue(const payreq_scene *scene, ev_out *out) {
    int32_t today = payreq_local_day(scene->now_s);
    uint32_t request = money_bank_next_overdue(scene->bank, today, 0);
    while (request != 0) {
        const money_bank_request *record = money_bank_request_of(scene->bank, request);
        if (record != NULL && payreq_free_pair(scene->raises, BANK_NOTIFY_PAYMENT_OVERDUE, request)) {
            return payreq_raise_payment(out, request, record->amount_cents);
        }
        request = money_bank_next_overdue(scene->bank, today, request);
    }
    return false;
}

static bool night_gap(const payreq_scene *scene, int32_t night, int64_t *gap_cents) {
    const money_bank_night *viva;
    const money_sales_shared_night *fiscal;
    int64_t viva_cents;
    int64_t card_cents;
    *gap_cents = 0;
    if (scene->sales == NULL || !money_bank_night_final(scene->bank, night)) return false;
    if (!money_sales_shared_night_final(scene->sales, night)) return false;
    viva = money_bank_night_of(scene->bank, night);
    fiscal = money_sales_shared_night_of(scene->sales, night);
    if (viva == NULL && fiscal == NULL) return false;
    viva_cents = viva != NULL ? viva->amount_cents : 0;
    card_cents = fiscal != NULL ? fiscal->card_cents : 0;
    return payreq_difference(viva_cents, card_cents, gap_cents) && *gap_cents > PAYREQ_GAP_MIN_CENTS;
}

static void watch_gaps(const payreq_scene *scene, ev_out *out) {
    int32_t tonight = eutime_night(scene->now_s, PAYREQ_UTC_OFFSET_S);
    for (int32_t night = tonight - PAYREQ_GAP_LOOKBACK_NIGHTS; night < tonight; night++) {
        int64_t gap_cents = 0;
        if (!night_gap(scene, night, &gap_cents)) continue;
        if (!payreq_free_pair(scene->raises, BANK_NOTIFY_CARD_GAP, (uint32_t)night)) continue;
        if (payreq_raise_gap(out, night, gap_cents)) return;
    }
}

void payreq_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    payreq_scene scene;
    (void)event;
    if (!scene_of(view, head, &scene)) return;
    if (!watch_overdue(&scene, out)) watch_gaps(&scene, out);
}

void payreq_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const payreq_raises *raises = payreq_read_raises(view);
    const payreq_pending *pending;
    bank_raise_refused refused;
    (void)head;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    pending = payreq_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return;
    memset(&refused, 0, sizeof refused);
    refused.kind = pending->kind;
    payreq_subject_put(refused.subject, pending->subject);
    (void)payreq_emit_raise_refused(out, &refused);
}
