#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthchange/src/monthchange_inner.h"

const clockwake_probe monthchange_clock_probe = {.selector = "books.monthchange_raises",
                                                 .wake_offset = offsetof(monthchange_raises, wake_s),
                                                 .need = monthchange_need_view};

static clockwake_need next_change(const monthchange_scene *scene) {
    int32_t today = eutime_local_day(scene->now_s, MONTHCHECK_UTC_OFFSET_S);
    int64_t day_end = eutime_local_to_utc(today + 1, 0, MONTHCHECK_UTC_OFFSET_S);
    return clockwake_data(day_end - scene->now_s, true);
}

clockwake_need monthchange_need(const monthchange_world *world, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    clockwake_need one = {.seconds = 1, .data_time = false};
    monthchange_scene scene;
    monthchange_plan plan;
    monthchange_scene_state state = monthchange_scene_of(world, time_us, &scene);
    if (state == MONTHCHANGE_SCENE_NONE) return none;
    if (state == MONTHCHANGE_SCENE_UNKNOWN) return clockwake_data(0, false);
    if (monthchange_next_raise(&scene, &plan)) return one;
    return next_change(&scene);
}

clockwake_need monthchange_need_view(const ev_view *view, int64_t time_us) {
    monthchange_world world = monthchange_world_of(view);
    return monthchange_need(&world, time_us);
}

monthchange_raises *monthchange_book_after(ev_out *out, const monthchange_raises *raises) {
    uint32_t bytes = 0;
    monthchange_raises *copy = ev_scratch(out, &bytes);
    if (raises == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    memcpy(copy, raises, sizeof *copy);
    return copy;
}

void monthchange_post_step(const ev_view *view, const ev_head *head, const monthchange_raises *after, ev_out *out) {
    monthchange_world world = monthchange_world_of(view);
    uint32_t wake_s;
    if (world.raises == NULL) return;
    wake_s = world.raises->wake_s;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_step(out, BOOKS_CLOCK_WAKE, monthchange_need(&world, head->time_us), wake_s);
}

static bool window_counts(const ev_view *view, const ev_head *head) {
    const monthend_months *months = monthchange_read_months(view);
    int32_t today;
    if (months == NULL) return false;
    if (!ev_time_known(head) || head->time_us < MONTHCHANGE_MICROSECONDS) return true;
    today = eutime_local_day(head->time_us / MONTHCHANGE_MICROSECONDS, MONTHCHECK_UTC_OFFSET_S);
    return monthchange_window_closed(months, eutime_month_first(eutime_month_first(today) - 1));
}

void monthchange_post_lifted(const ev_view *view, const ev_head *head, ev_out *out) {
    const monthchange_raises *raises = monthchange_read_raises(view);
    clockwake_need lifted = {.seconds = 1, .data_time = false};
    if (raises == NULL || !window_counts(view, head)) return;
    (void)clockwake_after_step(out, BOOKS_CLOCK_WAKE, lifted, raises->wake_s);
}

void monthchange_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    monthchange_world world = monthchange_world_of(view);
    monthchange_raises *after = monthchange_book_after(out, world.raises);
    monthchange_scene scene;
    monthchange_plan plan;
    if (monthchange_scene_of(&world, head->time_us, &scene) == MONTHCHANGE_SCENE_OPEN &&
        monthchange_next_raise(&scene, &plan)) {
        monthchange_raise(out, &plan);
        if (after != NULL) monthchange_raises_on_raise(after, head, &plan.raise);
    }
    if (world.raises == NULL) return;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_tick(out, BOOKS_CLOCK_WAKE, monthchange_need(&world, head->time_us), event);
}

void monthchange_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    monthchange_world world = monthchange_world_of(view);
    (void)event;
    if (world.raises == NULL) return;
    (void)clockwake_after_start(out, BOOKS_CLOCK_WAKE, monthchange_need(&world, head->time_us));
}

void monthchange_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out) {
    monthchange_raises *after = monthchange_book_after(out, monthchange_read_raises(view));
    if (after != NULL) monthchange_raises_on_opened(after, head, event);
    monthchange_post_step(view, head, after, out);
}

void monthchange_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out) {
    monthchange_raises *after = monthchange_book_after(out, monthchange_read_raises(view));
    if (after != NULL) monthchange_raises_on_rejected(after, head, event);
    monthchange_post_step(view, head, after, out);
}


void monthchange_on_answered(const ev_view *view, const ev_head *head, const books_answered *event, ev_out *out) {
    (void)event;
    monthchange_post_step(view, head, NULL, out);
}

void monthchange_on_answered_batch(const ev_view *view, const ev_head *head, const books_answered_batch *event, ev_out *out) {
    (void)event;
    monthchange_post_step(view, head, NULL, out);
}
