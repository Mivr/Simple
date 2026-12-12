#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/cardpay.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

static payreq_scene_state now_of(int64_t time_us, int64_t *now_s) {
    *now_s = 0;
    if (time_us == INT64_MIN) return PAYREQ_SCENE_UNKNOWN;
    if (time_us < PAYREQ_MICROSECONDS) return PAYREQ_SCENE_NONE;
    *now_s = time_us / PAYREQ_MICROSECONDS;
    return *now_s <= (int64_t)UINT32_MAX ? PAYREQ_SCENE_OPEN : PAYREQ_SCENE_NONE;
}

payreq_scene_state payreq_scene_of(const payreq_world *world, int64_t time_us, payreq_scene *scene) {
    scene->raises = world->raises;
    scene->bank = world->bank;
    scene->sales = world->sales;
    scene->now_s = 0;
    if (scene->raises == NULL || scene->bank == NULL || !payreq_pending_room(scene->raises)) return PAYREQ_SCENE_NONE;
    return now_of(time_us, &scene->now_s);
}

static bool plan_overdue(const payreq_scene *scene, payreq_plan *plan) {
    int32_t today = payreq_local_day(scene->now_s);
    uint32_t request = money_bank_next_overdue(scene->bank, today, 0);
    while (request != 0) {
        const money_bank_request *record = money_bank_request_of(scene->bank, request);
        if (record != NULL && payreq_free_pair(scene->raises, BANK_NOTIFY_PAYMENT_OVERDUE, request)) {
            payreq_plan_payment(plan, request, record->amount_cents);
            return true;
        }
        request = money_bank_next_overdue(scene->bank, today, request);
    }
    return false;
}

static bool plan_gaps(const payreq_scene *scene, payreq_plan *plan) {
    int32_t tonight = eutime_night(scene->now_s, PAYREQ_UTC_OFFSET_S);
    for (int32_t night = tonight - PAYREQ_GAP_LOOKBACK_NIGHTS; night < tonight; night++) {
        int64_t gap_cents = 0;
        if (!cardpay_gap(scene->bank, scene->sales, night, &gap_cents)) continue;
        if (!payreq_free_pair(scene->raises, BANK_NOTIFY_CARD_GAP, (uint32_t)night)) continue;
        if (payreq_plan_gap(plan, night, gap_cents)) return true;
    }
    return false;
}

bool payreq_next_raise(const payreq_scene *scene, payreq_plan *plan) {
    return plan_overdue(scene, plan) || plan_gaps(scene, plan);
}

static bool answer_refusal(const ev_view *view, const ev_step_refused *event, bank_raise_refused *refused) {
    const payreq_raises *raises = payreq_read_raises(view);
    const payreq_pending *pending;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return false;
    pending = payreq_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return false;
    memset(refused, 0, sizeof *refused);
    refused->kind = pending->kind;
    payreq_subject_put(refused->subject, pending->subject);
    return true;
}

void payreq_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    bank_raise_refused refused;
    payreq_raises *after = payreq_book_after(out, payreq_read_raises(view));
    if (answer_refusal(view, event, &refused) && payreq_emit_raise_refused(out, &refused) && after != NULL) {
        payreq_raises_on_raise_refused(after, head, &refused);
    }
    payreq_post_step(view, head, after, out);
}
