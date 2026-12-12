#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/src/labourwatch_inner.h"

const clockwake_probe labourwatch_clock_probe = {.selector = "staff.labourwatch_raises",
                                                 .wake_offset = offsetof(labourwatch_raises, wake_s),
                                                 .need = labourwatch_need_view};

labourwatch_world labourwatch_world_of(const ev_view *view) {
    labourwatch_world world = {.raises = labourwatch_read_raises(view), .contracts = labourwatch_read_contracts(view),
                               .roster = labourwatch_read_roster(view), .calendar = labourwatch_read_calendar(view),
                               .money = labourwatch_read_money(view)};
    return world;
}

static clockwake_need next_change(const labourwatch_scene *scene) {
    int64_t day_end = eutime_local_to_utc(scene->today + 1, 0, LABOURWATCH_UTC_OFFSET_S);
    int64_t night_end = eutime_night_start_utc(scene->tonight + 1, LABOURWATCH_UTC_OFFSET_S);
    int64_t until = day_end < night_end ? day_end : night_end;
    return clockwake_data(until - scene->now_s, true);
}

clockwake_need labourwatch_need(const labourwatch_world *world, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    clockwake_need one = {.seconds = 1, .data_time = false};
    labourwatch_scene scene;
    labourwatch_plan plan;
    labourwatch_scene_state state = labourwatch_scene_of(world, time_us, &scene);
    if (state == LABOURWATCH_SCENE_NONE) return none;
    if (state == LABOURWATCH_SCENE_UNKNOWN) return clockwake_data(0, false);
    if (labourwatch_next_raise(&scene, &plan)) return one;
    return next_change(&scene);
}

clockwake_need labourwatch_need_view(const ev_view *view, int64_t time_us) {
    labourwatch_world world = labourwatch_world_of(view);
    return labourwatch_need(&world, time_us);
}

labourwatch_raises *labourwatch_book_after(ev_out *out, const labourwatch_raises *raises) {
    uint32_t bytes = 0;
    labourwatch_raises *copy = ev_scratch(out, &bytes);
    if (raises == NULL || copy == NULL || bytes < sizeof *copy) return NULL;
    memcpy(copy, raises, sizeof *copy);
    return copy;
}

void labourwatch_post_step(const ev_view *view, const ev_head *head, const labourwatch_raises *after, ev_out *out) {
    labourwatch_world world = labourwatch_world_of(view);
    uint32_t wake_s;
    if (world.raises == NULL) return;
    wake_s = world.raises->wake_s;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_step(out, STAFF_CLOCK_WAKE, labourwatch_need(&world, head->time_us), wake_s);
}

void labourwatch_post_lifted(const ev_view *view, ev_out *out) {
    const labourwatch_raises *raises = labourwatch_read_raises(view);
    clockwake_need lifted = {.seconds = 1, .data_time = false};
    if (raises == NULL) return;
    (void)clockwake_after_step(out, STAFF_CLOCK_WAKE, lifted, raises->wake_s);
}

void labourwatch_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    labourwatch_world world = labourwatch_world_of(view);
    labourwatch_raises *after = labourwatch_book_after(out, world.raises);
    labourwatch_scene scene;
    labourwatch_plan plan;
    if (labourwatch_scene_of(&world, head->time_us, &scene) == LABOURWATCH_SCENE_OPEN &&
        labourwatch_next_raise(&scene, &plan)) {
        notify_raise raise = labourwatch_raise_of(&plan);
        labourwatch_raise(out, &plan);
        if (after != NULL) labourwatch_raises_on_raise(after, head, &raise, (ev_bytes){0});
    }
    if (world.raises == NULL) return;
    if (after != NULL) world.raises = after;
    (void)clockwake_after_tick(out, STAFF_CLOCK_WAKE, labourwatch_need(&world, head->time_us), event);
}

void labourwatch_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    labourwatch_world world = labourwatch_world_of(view);
    (void)event;
    if (world.raises == NULL) return;
    (void)clockwake_after_start(out, STAFF_CLOCK_WAKE, labourwatch_need(&world, head->time_us));
}

void labourwatch_on_opened(const ev_view *view, const ev_head *head, const notify_opened *event, ev_out *out) {
    labourwatch_raises *after = labourwatch_book_after(out, labourwatch_read_raises(view));
    if (after != NULL) labourwatch_raises_on_opened(after, head, event, (ev_bytes){0});
    labourwatch_post_step(view, head, after, out);
}

void labourwatch_on_rejected(const ev_view *view, const ev_head *head, const notify_rejected *event, ev_out *out) {
    labourwatch_raises *after = labourwatch_book_after(out, labourwatch_read_raises(view));
    if (after != NULL) labourwatch_raises_on_rejected(after, head, event);
    labourwatch_post_step(view, head, after, out);
}
