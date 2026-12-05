#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static const uint64_t MICROSECONDS_PER_MILLISECOND = 1000;

bool evhost_waits_listed(const evhost_config *config) {
    if (config->wait_kind_count == 0) return true;
    return config->wait_kind_count <= EVHOST_MAX_WAIT_KINDS && config->wait_kinds != NULL;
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

bool evhost_wait_holds(const evhost *host, const evhost_input *input) {
    if (host->waits[input->system].held || input->len > EVHOST_WAIT_BYTES) return false;
    if (evinbox_count(&host->inboxes[input->system]) > 0) return false;
    return may_wait(host, input->system, input->kind);
}

void evhost_wait_hold(evhost *host, const evhost_input *input) {
    evhost_waits *waits = &host->waits[input->system];
    memset(waits->bytes, 0, sizeof waits->bytes);
    if (input->len > 0) memcpy(waits->bytes, input->payload, input->len);
    waits->len = input->len;
    waits->kind = input->kind;
    waits->stamp_us = evhost_wall_stamp(host);
    waits->due = false;
    waits->held = true;
}

bool evhost_wait_ready(const evhost *host, uint16_t system, bool late) {
    const evhost_waits *waits = &host->waits[system];
    if (!waits->held) return false;
    return late || host->flushing || waits->due;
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
        if (!waits->held || evinbox_count(&host->inboxes[system]) > 0) continue;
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
        if (host->waits[system].held) return true;
    }
    return false;
}
