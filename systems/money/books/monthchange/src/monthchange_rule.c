#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthchange/src/monthchange_inner.h"

enum { MONTH_TEXT_BYTES = 7, LEAD_BYTES = 13, REST_BYTES = 8, TITLE_BYTES = LEAD_BYTES + MONTH_TEXT_BYTES + REST_BYTES };

static const char LEAD[] = "Closed month ";
static const char REST[] = " changed";

_Static_assert(sizeof LEAD == LEAD_BYTES + 1 && sizeof REST == REST_BYTES + 1, "the title parts");
_Static_assert(TITLE_BYTES <= NOTIFY_TITLE_MAX, "the title fits a notify title");

static bool inputs_complete(const monthcheck_inputs *inputs) {
    return inputs->bank != NULL && inputs->months != NULL && inputs->recon != NULL && inputs->fiscal != NULL &&
           inputs->ledger != NULL && inputs->invoices != NULL && inputs->sales != NULL && inputs->venue != NULL;
}

monthchange_world monthchange_world_of(const ev_view *view) {
    monthchange_world world = {
        .raises = monthchange_read_raises(view),
        .inputs = {.bank = monthchange_read_book(view), .months = monthchange_read_months(view),
                   .recon = monthchange_read_matches(view), .fiscal = monthchange_read_fiscal(view),
                   .ledger = monthchange_read_ledger(view), .invoices = monthchange_read_invoices(view),
                   .sales = monthchange_read_sales(view), .venue = monthchange_read_venue(view)}};
    return world;
}

static monthchange_scene_state now_of(int64_t time_us, int64_t *now_s) {
    *now_s = 0;
    if (time_us == INT64_MIN) return MONTHCHANGE_SCENE_UNKNOWN;
    if (time_us < MONTHCHANGE_MICROSECONDS) return MONTHCHANGE_SCENE_NONE;
    *now_s = time_us / MONTHCHANGE_MICROSECONDS;
    return *now_s <= (int64_t)UINT32_MAX ? MONTHCHANGE_SCENE_OPEN : MONTHCHANGE_SCENE_NONE;
}

static int32_t month_before(int64_t now_s) {
    int32_t today = eutime_local_day(now_s, MONTHCHECK_UTC_OFFSET_S);
    return today > 0 ? eutime_month_first(eutime_month_first(today) - 1) : 0;
}

monthchange_scene_state monthchange_scene_of(const monthchange_world *world, int64_t time_us, monthchange_scene *scene) {
    monthchange_scene_state state;
    scene->world = *world;
    scene->now_s = 0;
    scene->month = 0;
    if (world->raises == NULL || !monthchange_pending_room(world->raises)) return MONTHCHANGE_SCENE_NONE;
    if (!inputs_complete(&world->inputs)) return MONTHCHANGE_SCENE_NONE;
    state = now_of(time_us, &scene->now_s);
    if (state == MONTHCHANGE_SCENE_OPEN) scene->month = month_before(scene->now_s);
    return state;
}

static const monthend_month_row *closed_row(const monthend_months *months, int32_t month) {
    const monthend_month_row *row = monthend_month_of(months, month);
    return row != NULL && row->state == MONTHEND_STATE_CLOSED ? row : NULL;
}

bool monthchange_window_closed(const monthend_months *months, int32_t month) {
    for (uint32_t step = 0; step < MONTHCHECK_CHANGED_MONTHS && month >= BOOKS_DAY_MIN; step++) {
        if (closed_row(months, month) != NULL) return true;
        month = eutime_month_first(month - 1);
    }
    return false;
}

static bool plan_of(monthchange_plan *plan, monthchange_key key) {
    char text[MONTH_TEXT_BYTES];
    memset(plan, 0, sizeof *plan);
    if (eutime_month_to_text(key.month, text, sizeof text) != MONTH_TEXT_BYTES) return false;
    plan->raise.kind = BOOKS_NOTIFY_CLOSED_CHANGED;
    monthchange_subject_put(plan->raise.subject, key);
    memcpy(plan->title, LEAD, LEAD_BYTES);
    memcpy(plan->title + LEAD_BYTES, text, MONTH_TEXT_BYTES);
    memcpy(plan->title + LEAD_BYTES + MONTH_TEXT_BYTES, REST, REST_BYTES);
    plan->raise.title_bytes = TITLE_BYTES;
    return true;
}

static bool month_owed(const monthchange_scene *scene, int32_t month, monthchange_key *key) {
    const monthend_month_row *row = closed_row(scene->world.inputs.months, month);
    if (row == NULL) return false;
    key->month = month;
    key->closes = row->closes;
    if (monthchange_raised(scene->world.raises, month, row->closes)) return false;
    if (monthchange_waiting(scene->world.raises, month, row->closes)) return false;
    return monthcheck_month_changed(&scene->world.inputs, month);
}

bool monthchange_next_raise(const monthchange_scene *scene, monthchange_plan *plan) {
    monthchange_key key = {0};
    int32_t month = scene->month;
    for (uint32_t step = 0; step < MONTHCHECK_CHANGED_MONTHS && month >= BOOKS_DAY_MIN; step++) {
        if (month_owed(scene, month, &key)) return plan_of(plan, key);
        month = eutime_month_first(month - 1);
    }
    return false;
}

void monthchange_raise(ev_out *out, const monthchange_plan *plan) {
    unsigned char *tail = monthchange_emit_notify_raise(out, &plan->raise, plan->raise.title_bytes);
    if (tail == NULL) return;
    memcpy(tail, plan->title, plan->raise.title_bytes);
    ev_commit(out);
}

static bool answer_refusal(const ev_view *view, const ev_step_refused *event, books_raise_refused *refused) {
    const monthchange_raises *raises = monthchange_read_raises(view);
    const monthchange_pending *pending;
    if (raises == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return false;
    pending = monthchange_pending_by_seq(raises, event->origin_seq);
    if (pending == NULL) return false;
    memset(refused, 0, sizeof *refused);
    refused->kind = BOOKS_NOTIFY_CLOSED_CHANGED;
    monthchange_subject_put(refused->subject, (monthchange_key){.month = pending->month, .closes = pending->closes});
    return true;
}

void monthchange_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    books_raise_refused refused;
    monthchange_raises *after;
    if (!answer_refusal(view, event, &refused)) return;
    (void)monthchange_emit_raise_refused(out, &refused);
    after = monthchange_book_after(out, monthchange_read_raises(view));
    if (after != NULL) monthchange_raises_on_raise_refused(after, head, &refused);
    monthchange_post_step(view, head, after, out);
}
