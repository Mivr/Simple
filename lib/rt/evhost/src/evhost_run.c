#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static evhost_rc link_state(evhost *host, uint16_t system, evlink_delivery *delivery, bool *ready) {
    evlink_rc result = evlink_peek(&host->links, system, delivery);
    *ready = result == EVLINK_OK;
    if (result == EVLINK_OK || result == EVLINK_END) return EVHOST_OK;
    return result == EVLINK_CORRUPT ? EVHOST_CORRUPT : EVHOST_IO;
}

static evhost_rc inbox_step(evhost_group *group, uint16_t system) {
    evhost *host = group->host;
    evinbox *inbox = &host->inboxes[system];
    evinbox_entry entry;
    evstep_input input = {.system = system, .stored = false, .origin = NULL};
    evhost_rc result;
    if (!evinbox_peek(inbox, &entry)) return EVHOST_DAMAGED;
    input.head = (ev_head){.len = entry.len, .kind = entry.kind, .reserved = 0, .seq = host->next_seq[system],
                           .cause = 0, .time_us = evhost_wall_stamp(host)};
    input.payload = entry.payload;
    result = evhost_group_step(group, &input, EVHOST_DAMAGED);
    if (result != EVHOST_OK) return result;
    evinbox_take(inbox);
    return EVHOST_OK;
}

static evhost_rc held_step(evhost_group *group, uint16_t system) {
    evhost *host = group->host;
    evhost_waits *waits = &host->waits[system];
    evstep_input input = {.system = system, .stored = false, .origin = NULL, .payload = waits->bytes};
    evhost_rc result;
    input.head = (ev_head){.len = waits->len, .kind = waits->kind, .reserved = 0, .seq = host->next_seq[system],
                           .cause = 0, .time_us = evhost_wall_stamp(host)};
    result = evhost_group_step(group, &input, EVHOST_DAMAGED);
    if (result != EVHOST_OK) return result;
    waits->held = false;
    host->inboxes[system].inbox_next = false;
    return EVHOST_OK;
}

static evhost_rc link_step(evhost_group *group, uint16_t system, const evlink_delivery *delivery) {
    evhost *host = group->host;
    const rawfile_record *record = &delivery->record;
    rawfile_origin origin = {.system = record->system, .seq = record->head.seq, .offset = record->offset};
    evstep_input input = {.system = system, .stored = true, .origin = &origin, .payload = record->payload};
    evhost_rc result;
    input.head = (ev_head){.len = record->head.len, .kind = delivery->kind, .reserved = 0,
                           .seq = host->next_seq[system], .cause = 0, .time_us = record->head.time_us};
    result = evhost_group_step(group, &input, EVHOST_CORRUPT);
    if (result != EVHOST_OK) return result;
    evlink_take(&host->links, system);
    evinbox_link_taken(&host->inboxes[system]);
    return EVHOST_OK;
}

static uint16_t queue_kind(const evhost *host, uint16_t system) {
    evinbox_entry entry;
    if (host->waits[system].held) return host->waits[system].kind;
    return evinbox_peek(&host->inboxes[system], &entry) ? entry.kind : EV_NO_KIND;
}

static bool queue_first(const evhost *host, uint16_t system, bool link_ready) {
    if (host->waits[system].held) return !link_ready || host->inboxes[system].inbox_next;
    return evinbox_first(&host->inboxes[system], link_ready);
}

static evhost_rc queue_step(evhost_group *group, uint16_t system) {
    if (group->host->waits[system].held) return held_step(group, system);
    return inbox_step(group, system);
}

static bool inbox_ready(const evhost_group *group, uint16_t system) {
    const evhost *host = group->host;
    return evinbox_count(&host->inboxes[system]) > 0 || evhost_wait_ready(host, system, group->late);
}

static evhost_rc take_turn(evhost_group *group, uint16_t system, bool *took) {
    evhost *host = group->host;
    evlink_delivery delivery;
    bool link_ready = false;
    bool inbox_now;
    bool from_inbox;
    evhost_rc result = link_state(host, system, &delivery, &link_ready);
    *took = false;
    if (result != EVHOST_OK) return result;
    if (!evinbox_sound(&host->inboxes[system])) return EVHOST_DAMAGED;
    inbox_now = inbox_ready(group, system);
    if (!link_ready && !inbox_now) return EVHOST_OK;
    from_inbox = inbox_now && queue_first(host, system, link_ready);
    group->full = !evhost_group_fits(group, system, from_inbox ? queue_kind(host, system) : delivery.kind, !from_inbox);
    if (group->full) return EVHOST_OK;
    *took = true;
    return from_inbox ? queue_step(group, system) : link_step(group, system, &delivery);
}

static bool group_open(const evhost_group *group, uint16_t idle, uint16_t count) {
    if (group->full || idle >= count || group->refused_system != EVHOST_NONE) return false;
    return group->steps < group->host->config.group_steps;
}

static void link_area(const evhost_group *group) {
    evhost *host = group->host;
    if (host->config.links_in_group) evlink_area(&host->links, group->area.bytes, group->base, group->area.used);
}

static evhost_rc fill_pass(evhost_group *group) {
    evhost *host = group->host;
    uint16_t count = evplan_system_count(&host->plan);
    uint16_t system = host->last_system >= count ? 0 : (uint16_t)((host->last_system + 1u) % count);
    uint16_t idle = 0;
    while (group_open(group, idle, count)) {
        bool took = false;
        evhost_rc result;
        link_area(group);
        result = take_turn(group, system, &took);
        if (result != EVHOST_OK) return result;
        if (took) host->last_system = system;
        idle = took ? 0 : (uint16_t)(idle + 1u);
        system = (uint16_t)((system + 1u) % count);
    }
    return EVHOST_OK;
}

static evhost_rc fill_group(evhost_group *group) {
    evhost_rc result = fill_pass(group);
    if (result == EVHOST_OK && group_open(group, 0, 1) && evhost_inbox_left(group->host)) {
        group->late = true;
        result = fill_pass(group);
    }
    evlink_area(&group->host->links, NULL, 0, 0);
    return result;
}

static evhost_rc any_ready(evhost *host, bool *ready) {
    uint16_t count = evplan_system_count(&host->plan);
    *ready = false;
    for (uint16_t system = 0; system < count && !*ready; system++) {
        evlink_delivery delivery;
        bool link_ready = false;
        evhost_rc result = link_state(host, system, &delivery, &link_ready);
        if (result != EVHOST_OK) return result;
        if (!evinbox_sound(&host->inboxes[system])) return EVHOST_DAMAGED;
        *ready = link_ready || evinbox_count(&host->inboxes[system]) > 0 || evhost_wait_ready(host, system, false);
    }
    return EVHOST_OK;
}

static evhost_rc read_space(evhost *host) {
    const ports_kfs_t *files = &host->config.files;
    uint64_t free_bytes = 0;
    if (files->ops->free_bytes(files->ctx, &free_bytes) != PORTS_KFS_OK) return EVHOST_IO;
    host->free_bytes = free_bytes;
    return EVHOST_OK;
}

static void report_ran(const evhost_group *group, evhost_ran *ran) {
    if (ran == NULL) return;
    ran->steps = group->steps;
    ran->records = group->records;
    ran->bytes = group->area.used;
    ran->refused = group->refused;
    ran->outlets = group->outlets;
}

static evhost_rc run_group(evhost *host, evhost_ran *ran) {
    evhost_group group;
    evhost_rc result;
    evhost_group_start(&group, host);
    result = fill_group(&group);
    if (result != EVHOST_OK) {
        report_ran(&group, ran);
        return evhost_fail(host, result);
    }
    if (group.steps == 0) return EVHOST_IDLE;
    result = evhost_group_finish(&group);
    report_ran(&group, ran);
    return result;
}

static evhost_rc find_ready(evhost *host, bool *ready) {
    evhost_rc result = read_space(host);
    if (result == EVHOST_OK) result = any_ready(host, ready);
    if (result != EVHOST_OK) return result;
    if (host->config.wait_kind_count > 0 && evhost_waits_due(host)) *ready = true;
    return EVHOST_OK;
}

evhost_rc evhost_run(evhost *host, evhost_ran *ran) {
    bool ready = false;
    evhost_rc result;
    if (ran != NULL) memset(ran, 0, sizeof *ran);
    if (host == NULL) return EVHOST_ARG;
    if (!host->open) return EVHOST_NOT_OPEN;
    if (host->delivering || host->starting) return EVHOST_ARG;
    result = find_ready(host, &ready);
    if (result != EVHOST_OK) return evhost_fail(host, result);
    if (!ready) return EVHOST_IDLE;
    if (host->free_bytes < host->step_mark) return EVHOST_LOW_SPACE;
    return run_group(host, ran);
}

void evhost_flush(evhost *host) {
    uint32_t groups = 0;
    if (!host->open || host->starting || !evhost_inbox_left(host)) return;
    host->flushing = true;
    while (groups < EVHOST_FLUSH_GROUPS && evhost_run(host, NULL) == EVHOST_OK) groups++;
    host->flushing = false;
}

evhost_rc evhost_open_space(evhost *host, evhost_report *report) {
    evhost_rc result = read_space(host);
    report->free_bytes = host->free_bytes;
    return result;
}
