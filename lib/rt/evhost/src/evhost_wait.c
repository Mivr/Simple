#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static const uint64_t MICROSECONDS_PER_MILLISECOND = 1000;

bool evhost_waits_listed(const evhost_config *config) {
    if (config->wait_kind_count == 0) return true;
    if (config->wait_kind_count > EVHOST_MAX_WAIT_KINDS || config->wait_kinds == NULL) return false;
    for (uint16_t index = 0; index < config->wait_kind_count; index++) {
        if (config->wait_kinds[index].system >= config->application->system_count) return false;
    }
    return true;
}

bool evhost_waits_hold(const evhost *host) {
    for (uint16_t index = 0; index < host->config.wait_kind_count; index++) {
        const evhost_wait_kind *wait = &host->config.wait_kinds[index];
        const evplan_kind *kind = evplan_kind_of(&host->plan, wait->system, wait->kind);
        if (kind == NULL || (kind->flags & EVPLAN_INPUT) == 0 || wait->kind == EV_KIND_STARTED) return false;
    }
    return true;
}

static bool may_wait(const evhost *host, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < host->config.wait_kind_count; index++) {
        const evhost_wait_kind *wait = &host->config.wait_kinds[index];
        if (wait->system == system && wait->kind == kind) return true;
    }
    return false;
}

void evhost_wait_pushed(evhost *host, uint16_t system, uint16_t kind) {
    evhost_waits *waits = &host->waits[system];
    waits->pushed++;
    if (!may_wait(host, system, kind)) {
        waits->plain = waits->pushed;
        return;
    }
    if (waits->stamped > waits->taken) return;
    waits->stamped = waits->pushed;
    waits->stamp_us = evhost_wall_stamp(host);
}

void evhost_wait_taken(evhost *host, uint16_t system) {
    host->waits[system].taken++;
}

bool evhost_inbox_plain(const evhost *host, uint16_t system) {
    const evhost_waits *waits = &host->waits[system];
    if (host->flushing || waits->due) return true;
    return waits->plain > waits->taken || waits->stamped <= waits->taken;
}

static bool waited(int64_t stamp_us, int64_t now_us) {
    if (stamp_us == INT64_MIN || now_us == INT64_MIN || now_us < stamp_us) return true;
    return (uint64_t)now_us - (uint64_t)stamp_us >= (uint64_t)EVHOST_WAIT_MS * MICROSECONDS_PER_MILLISECOND;
}

bool evhost_waits_due(evhost *host) {
    uint16_t count = evplan_system_count(&host->plan);
    int64_t now_us = 0;
    bool read = false;
    bool any = false;
    for (uint16_t system = 0; system < count; system++) {
        evhost_waits *waits = &host->waits[system];
        waits->due = false;
        if (evinbox_count(&host->inboxes[system]) == 0 || evhost_inbox_plain(host, system)) continue;
        if (!read) now_us = evhost_wall_stamp(host);
        read = true;
        waits->due = waited(waits->stamp_us, now_us);
        any = any || waits->due;
    }
    return any;
}

bool evhost_inbox_left(const evhost *host) {
    uint16_t count = evplan_system_count(&host->plan);
    if (host->config.wait_kind_count == 0) return false;
    for (uint16_t system = 0; system < count; system++) {
        if (evinbox_count(&host->inboxes[system]) > 0) return true;
    }
    return false;
}
