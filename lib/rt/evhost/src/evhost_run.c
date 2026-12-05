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
    if (result == EVHOST_OK) evinbox_take(inbox);
    return result;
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

static uint16_t inbox_kind(const evinbox *inbox) {
    evinbox_entry entry;
    return evinbox_peek(inbox, &entry) ? entry.kind : EV_NO_KIND;
}

static evhost_rc take_turn(evhost_group *group, uint16_t system, bool *took, bool *full) {
    evhost *host = group->host;
    evlink_delivery delivery;
    bool link_ready = false;
    bool from_inbox;
    evhost_rc result = link_state(host, system, &delivery, &link_ready);
    *took = false;
    if (result != EVHOST_OK) return result;
    if (!evinbox_sound(&host->inboxes[system])) return EVHOST_DAMAGED;
    if (!link_ready && evinbox_count(&host->inboxes[system]) == 0) return EVHOST_OK;
    from_inbox = evinbox_first(&host->inboxes[system], link_ready);
    *full = !evhost_group_fits(group, system, from_inbox ? inbox_kind(&host->inboxes[system]) : delivery.kind,
                               !from_inbox);
    if (*full) return EVHOST_OK;
    *took = true;
    return from_inbox ? inbox_step(group, system) : link_step(group, system, &delivery);
}

static bool group_open(const evhost_group *group, bool full, uint16_t idle, uint16_t count) {
    if (full || idle >= count || group->refused_system != EVHOST_NONE) return false;
    return group->steps < group->host->config.group_steps;
}

static evhost_rc fill_group(evhost_group *group) {
    evhost *host = group->host;
    uint16_t count = evplan_system_count(&host->plan);
    uint16_t system = host->last_system >= count ? 0 : (uint16_t)((host->last_system + 1u) % count);
    uint16_t idle = 0;
    bool full = false;
    while (group_open(group, full, idle, count)) {
        bool took = false;
        evhost_rc result = take_turn(group, system, &took, &full);
        if (result != EVHOST_OK) return result;
        if (took) host->last_system = system;
        idle = took ? 0 : (uint16_t)(idle + 1u);
        system = (uint16_t)((system + 1u) % count);
    }
    return EVHOST_OK;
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
        *ready = link_ready || evinbox_count(&host->inboxes[system]) > 0;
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

evhost_rc evhost_run(evhost *host, evhost_ran *ran) {
    bool ready = false;
    evhost_rc result;
    if (ran != NULL) memset(ran, 0, sizeof *ran);
    if (host == NULL) return EVHOST_ARG;
    if (!host->open) return EVHOST_NOT_OPEN;
    if (host->delivering || host->starting) return EVHOST_ARG;
    result = read_space(host);
    if (result == EVHOST_OK) result = any_ready(host, &ready);
    if (result != EVHOST_OK) return evhost_fail(host, result);
    if (!ready) return EVHOST_IDLE;
    if (host->free_bytes < host->step_mark) return EVHOST_LOW_SPACE;
    return run_group(host, ran);
}

evhost_rc evhost_open_space(evhost *host, evhost_report *report) {
    evhost_rc result = read_space(host);
    report->free_bytes = host->free_bytes;
    return result;
}
