#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/invoices/watch/src/watch_inner.h"

const clockwake_probe watch_clock_probe = {.selector = "invoices.watch_raises",
                                           .wake_offset = offsetof(watch_raises, wake_s),
                                           .need = watch_need_view};

static clockwake_need next_change(const watch_scene *scene) {
    int64_t day_end = eutime_local_to_utc(scene->today + 1, 0, WATCH_UTC_OFFSET_S);
    return clockwake_data(day_end - scene->now_s, true);
}

clockwake_need watch_need(const watch_world *world, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    clockwake_need one = {.seconds = 1, .data_time = false};
    watch_scene scene;
    watch_plan plan;
    watch_scene_state state = watch_scene_of(world, time_us, &scene);
    if (state == WATCH_SCENE_NONE) return none;
    if (state == WATCH_SCENE_UNKNOWN) return clockwake_data(0, false);
    if (watch_next_raise(&scene, &plan)) return one;
    return next_change(&scene);
}

clockwake_need watch_need_view(const ev_view *view, int64_t time_us) {
    watch_world world = watch_world_of(view);
    return watch_need(&world, time_us);
}

watch_raises *watch_book_after(ev_out *out, const watch_raises *raises) {
    uint32_t bytes = 0;
    watch_raises *copy = ev_scratch(out, &bytes);
    if (raises == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    memcpy(copy, raises, sizeof *copy);
    return copy;
}

void watch_post_step(const ev_view *view, const ev_head *head, const watch_raises *after, ev_out *out) {
    watch_world world = watch_world_of(view);
    uint32_t wake_s;
    if (world.raises == NULL) return;
    wake_s = world.raises->wake_s;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_step(out, INVOICES_CLOCK_WAKE, watch_need(&world, head->time_us), wake_s);
}

void watch_post_lifted(const ev_view *view, ev_out *out) {
    const watch_raises *raises = watch_read_raises(view);
    clockwake_need lifted = {.seconds = 1, .data_time = false};
    if (raises == NULL) return;
    (void)clockwake_after_step(out, INVOICES_CLOCK_WAKE, lifted, raises->wake_s);
}

void watch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    watch_world world = watch_world_of(view);
    watch_raises *after = watch_book_after(out, world.raises);
    watch_scene scene;
    watch_plan plan;
    if (watch_scene_of(&world, head->time_us, &scene) == WATCH_SCENE_OPEN && watch_next_raise(&scene, &plan)) {
        watch_raise(out, &plan);
        if (after != NULL) watch_raises_on_raise(after, head, &plan.raise, (ev_bytes){0});
    }
    if (world.raises == NULL) return;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_tick(out, INVOICES_CLOCK_WAKE, watch_need(&world, head->time_us), event);
}

void watch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    watch_world world = watch_world_of(view);
    (void)event;
    if (world.raises == NULL) return;
    (void)clockwake_after_start(out, INVOICES_CLOCK_WAKE, watch_need(&world, head->time_us));
}

void watch_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out) {
    watch_raises *after = watch_book_after(out, watch_read_raises(view));
    if (after != NULL) watch_raises_on_opened(after, head, event, (ev_bytes){0});
    watch_post_step(view, head, after, out);
}

void watch_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out) {
    watch_raises *after = watch_book_after(out, watch_read_raises(view));
    if (after != NULL) watch_raises_on_rejected(after, head, event);
    watch_post_step(view, head, after, out);
}

void watch_on_answered_files(const ev_view *view, const ev_head *head, const invoices_answered_files *event,
                             ev_out *out) {
    (void)event;
    watch_post_step(view, head, NULL, out);
}

void watch_on_answered_list(const ev_view *view, const ev_head *head, const invoices_answered_list *event,
                            ev_out *out) {
    (void)event;
    watch_post_step(view, head, NULL, out);
}
