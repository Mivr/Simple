#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

const clockwake_probe monthcheck_clock_probe = {.selector = "books.monthcheck_raises",
                                                .wake_offset = offsetof(monthcheck_raises, wake_s),
                                                .need = monthcheck_need_view};

monthcheck_world monthcheck_world_of(const ev_view *view) {
    monthcheck_world world = {.raises = monthcheck_read_raises(view)};
    (void)monthcheck_inputs_of(view, &world.inputs);
    return world;
}

static clockwake_need next_change(const monthcheck_scene *scene) {
    int32_t today = eutime_local_day(scene->now_s, MONTHCHECK_UTC_OFFSET_S);
    int64_t day_end = eutime_local_to_utc(today + 1, 0, MONTHCHECK_UTC_OFFSET_S);
    return clockwake_data(day_end - scene->now_s, true);
}

clockwake_need monthcheck_need(const monthcheck_world *world, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    clockwake_need one = {.seconds = 1, .data_time = false};
    monthcheck_scene scene;
    monthcheck_plan plan;
    monthcheck_scene_state state = monthcheck_scene_of(world, time_us, &scene);
    if (state == MONTHCHECK_SCENE_NONE) return none;
    if (state == MONTHCHECK_SCENE_UNKNOWN) return clockwake_data(0, false);
    if (monthcheck_next_raise(&scene, &plan)) return one;
    return next_change(&scene);
}

clockwake_need monthcheck_need_view(const ev_view *view, int64_t time_us) {
    monthcheck_world world = monthcheck_world_of(view);
    return monthcheck_need(&world, time_us);
}

monthcheck_raises *monthcheck_book_after(ev_out *out, const monthcheck_raises *raises) {
    uint32_t bytes = 0;
    monthcheck_raises *copy = ev_scratch(out, &bytes);
    if (raises == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    memcpy(copy, raises, sizeof *copy);
    return copy;
}

void monthcheck_post_step(const ev_view *view, const ev_head *head, const monthcheck_raises *after, ev_out *out) {
    monthcheck_world world = monthcheck_world_of(view);
    uint32_t wake_s;
    if (world.raises == NULL) return;
    wake_s = world.raises->wake_s;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_step(out, BOOKS_CLOCK_WAKE, monthcheck_need(&world, head->time_us), wake_s);
}

void monthcheck_post_lifted(const ev_view *view, ev_out *out) {
    const monthcheck_raises *raises = monthcheck_read_raises(view);
    clockwake_need lifted = {.seconds = 1, .data_time = false};
    if (raises == NULL) return;
    (void)clockwake_after_step(out, BOOKS_CLOCK_WAKE, lifted, raises->wake_s);
}

void monthcheck_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    monthcheck_world world = monthcheck_world_of(view);
    monthcheck_raises *after = monthcheck_book_after(out, world.raises);
    monthcheck_scene scene;
    monthcheck_plan plan;
    if (monthcheck_scene_of(&world, head->time_us, &scene) == MONTHCHECK_SCENE_OPEN &&
        monthcheck_next_raise(&scene, &plan)) {
        monthcheck_raise(out, &plan);
        if (after != NULL) monthcheck_raises_on_raise(after, head, &plan.raise);
    }
    if (world.raises == NULL) return;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_tick(out, BOOKS_CLOCK_WAKE, monthcheck_need(&world, head->time_us), event);
}

void monthcheck_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    monthcheck_world world = monthcheck_world_of(view);
    (void)event;
    if (world.raises == NULL) return;
    (void)clockwake_after_start(out, BOOKS_CLOCK_WAKE, monthcheck_need(&world, head->time_us));
}

void monthcheck_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out) {
    monthcheck_raises *after = monthcheck_book_after(out, monthcheck_read_raises(view));
    if (after != NULL) monthcheck_raises_on_opened(after, head, event);
    monthcheck_post_step(view, head, after, out);
}

void monthcheck_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out) {
    monthcheck_raises *after = monthcheck_book_after(out, monthcheck_read_raises(view));
    if (after != NULL) monthcheck_raises_on_rejected(after, head, event);
    monthcheck_post_step(view, head, after, out);
}

