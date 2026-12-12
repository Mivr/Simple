#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

void evhost_shut(evhost *host) {
    const ports_lock_t *lock = &host->config.lock;
    if (!host->open && !host->starting) return;
    rawfile_close(&host->file);
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) evinbox_clear(&host->inboxes[system]);
    memset(host->waits, 0, sizeof host->waits);
    if (host->area != NULL) memset(host->area, 0, host->area_cap);
    host->open = false;
    host->starting = false;
    host->delivering = false;
    (void)lock->ops->release(lock->ctx);
}

evhost_rc evhost_fail(evhost *host, evhost_rc result) {
    evhost_shut(host);
    return result;
}

void evhost_close(evhost *host) {
    if (host == NULL || host->delivering) return;
    evhost_flush(host);
    evhost_shut(host);
}

void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context) {
    if (host == NULL || host->open || host->starting) return;
    host->blobs = window;
    host->blob_context = context;
}

bool evhost_is_open(const evhost *host) {
    return host != NULL && host->open;
}

bool evhost_has_input(const evhost *host) {
    uint16_t count;
    if (!evhost_is_open(host)) return false;
    count = evplan_system_count(&host->plan);
    for (uint16_t system = 0; system < count; system++) {
        if (evinbox_count(&host->inboxes[system]) > 0 || evhost_wait_ready(host, system, false)) return true;
    }
    return false;
}

uint64_t evhost_starts(const evhost *host) {
    return evhost_is_open(host) ? evlink_starts(&host->links) : 0;
}

uint64_t evhost_next_seq(const evhost *host, uint16_t system) {
    if (!evhost_is_open(host) || system >= evplan_system_count(&host->plan)) return 0;
    return host->next_seq[system];
}

uint64_t evhost_synced_end(const evhost *host) {
    return evhost_is_open(host) ? rawfile_synced_end(&host->file) : 0;
}

uint16_t evhost_selector(const evhost *host, uint16_t system, const char *name) {
    if (!evhost_is_open(host)) return EVHOST_NONE;
    return evplan_selector_named(&host->plan, system, name);
}

const void *evhost_state(const evhost *host, uint16_t system, uint16_t selector, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!evhost_is_open(host)) return NULL;
    return evplan_state(&host->plan, system, selector, bytes);
}

bool evhost_space_read(const evhost *host, evhost_space *space) {
    if (space == NULL) return false;
    memset(space, 0, sizeof *space);
    if (!evhost_is_open(host)) return false;
    space->free_bytes = host->free_bytes;
    space->step_mark = host->step_mark;
    space->push_mark = host->push_mark;
    return true;
}
