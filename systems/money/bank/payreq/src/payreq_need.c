#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

const clockwake_probe payreq_clock_probe = {.selector = "bank.payreq_raises",
                                            .wake_offset = offsetof(payreq_raises, wake_s),
                                            .need = payreq_need_view};

payreq_world payreq_world_of(const ev_view *view) {
    payreq_world world = {.raises = payreq_read_raises(view), .bank = payreq_read_bank(view),
                          .sales = payreq_read_sales(view)};
    return world;
}

static clockwake_need next_change(const payreq_scene *scene) {
    int32_t today = payreq_local_day(scene->now_s);
    int32_t tonight = eutime_night(scene->now_s, PAYREQ_UTC_OFFSET_S);
    int64_t day_end = eutime_local_to_utc(today + 1, 0, PAYREQ_UTC_OFFSET_S);
    int64_t night_end = eutime_night_start_utc(tonight + 1, PAYREQ_UTC_OFFSET_S);
    int64_t until = day_end < night_end ? day_end : night_end;
    return clockwake_data(until - scene->now_s, true);
}

clockwake_need payreq_need(const payreq_world *world, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    clockwake_need one = {.seconds = 1, .data_time = false};
    payreq_scene scene;
    payreq_plan plan;
    payreq_scene_state state = payreq_scene_of(world, time_us, &scene);
    if (state == PAYREQ_SCENE_NONE) return none;
    if (state == PAYREQ_SCENE_UNKNOWN) return clockwake_data(0, false);
    if (payreq_next_raise(&scene, &plan)) return one;
    return next_change(&scene);
}

clockwake_need payreq_need_view(const ev_view *view, int64_t time_us) {
    payreq_world world = payreq_world_of(view);
    return payreq_need(&world, time_us);
}

payreq_raises *payreq_book_after(ev_out *out, const payreq_raises *raises) {
    uint32_t bytes = 0;
    payreq_raises *copy = ev_scratch(out, &bytes);
    if (raises == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    memcpy(copy, raises, sizeof *copy);
    return copy;
}

void payreq_post_step(const ev_view *view, const ev_head *head, const payreq_raises *after, ev_out *out) {
    payreq_world world = payreq_world_of(view);
    uint32_t wake_s;
    if (world.raises == NULL) return;
    wake_s = world.raises->wake_s;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_step(out, BANK_CLOCK_WAKE, payreq_need(&world, head->time_us), wake_s);
}

void payreq_post_lifted(const ev_view *view, ev_out *out) {
    const payreq_raises *raises = payreq_read_raises(view);
    clockwake_need lifted = {.seconds = 1, .data_time = false};
    if (raises == NULL) return;
    (void)clockwake_after_step(out, BANK_CLOCK_WAKE, lifted, raises->wake_s);
}

void payreq_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    payreq_world world = payreq_world_of(view);
    payreq_raises *after = payreq_book_after(out, world.raises);
    payreq_scene scene;
    payreq_plan plan;
    if (payreq_scene_of(&world, head->time_us, &scene) == PAYREQ_SCENE_OPEN && payreq_next_raise(&scene, &plan)) {
        payreq_raise(out, &plan);
        if (after != NULL) payreq_raises_on_raise(after, head, &plan.raise, (ev_bytes){0});
    }
    if (world.raises == NULL) return;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_tick(out, BANK_CLOCK_WAKE, payreq_need(&world, head->time_us), event);
}

void payreq_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    payreq_world world = payreq_world_of(view);
    (void)event;
    if (world.raises == NULL) return;
    (void)clockwake_after_start(out, BANK_CLOCK_WAKE, payreq_need(&world, head->time_us));
}

void payreq_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out) {
    payreq_raises *after = payreq_book_after(out, payreq_read_raises(view));
    if (after != NULL) payreq_raises_on_opened(after, head, event, (ev_bytes){0});
    payreq_post_step(view, head, after, out);
}

void payreq_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out) {
    payreq_raises *after = payreq_book_after(out, payreq_read_raises(view));
    if (after != NULL) payreq_raises_on_rejected(after, head, event);
    payreq_post_step(view, head, after, out);
}

void payreq_on_answered(const ev_view *view, const ev_head *head, const bank_answered_requests *event, ev_out *out) {
    (void)event;
    payreq_post_step(view, head, NULL, out);
}
