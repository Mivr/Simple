#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/src/hostsim_internal.h"

typedef struct hostsim_watchset {
    const int *handles;
    size_t count;
    bool write;
} hostsim_watchset;

static hostsim_client *client_of(hostsim *sim, int handle) {
    uint32_t index;
    if (handle < HOSTSIM_FIRST_HANDLE) return NULL;
    index = (uint32_t)(handle - HOSTSIM_FIRST_HANDLE);
    return index < sim->client_count ? &sim->clients[index] : NULL;
}

static uint32_t available(const hostsim_client *client, uint64_t now) {
    uint32_t end = 0;
    for (uint32_t index = 0; index < client->chunk_count; index++) {
        const hostsim_chunk *chunk = &client->chunks[index];
        if (chunk->at_ms <= now && chunk->end > end) end = chunk->end;
    }
    return end;
}

static bool ended(const hostsim_client *client, uint64_t now) {
    return client->end_ms <= now && client->taken == client->request_len;
}

static bool broken(const hostsim_client *client, uint64_t now) {
    return client->reset_ms <= now;
}

static bool readable(const hostsim_client *client, uint64_t now) {
    return broken(client, now) || client->taken < available(client, now) || ended(client, now);
}

static bool waiting_at(const hostsim_client *client, uint64_t now) {
    return !client->accepted && !client->refused && client->arrive_ms <= now;
}

static hostsim_client *next_waiting(hostsim *sim, uint64_t now) {
    hostsim_client *found = NULL;
    for (uint32_t index = 0; index < sim->client_count; index++) {
        hostsim_client *client = &sim->clients[index];
        if (!waiting_at(client, now)) continue;
        if (found == NULL || client->arrive_ms < found->arrive_ms) found = client;
    }
    return found;
}

static int64_t sys_socket(void *context) {
    (void)context;
    return HOSTSIM_LISTENER_HANDLE;
}

static int64_t sys_reuse(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t sys_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    const hostsim *sim = context;
    (void)handle;
    (void)port;
    if (address[0] != 127 || address[1] != 0 || address[2] != 0 || address[3] != 1) return -EADDRNOTAVAIL;
    return sim->port_in_use ? -EADDRINUSE : 0;
}

static int64_t sys_listen(void *context, int handle, int backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    return 0;
}

static int64_t sys_name(void *context, int handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = HOSTSIM_PORT;
    return 0;
}

static int64_t sys_accept(void *context, int handle) {
    hostsim *sim = context;
    uint64_t now = hostsim_now_of(sim);
    hostsim_client *client = next_waiting(sim, now);
    if (handle != HOSTSIM_LISTENER_HANDLE || client == NULL) return -EAGAIN;
    client->accepted = true;
    client->accepted_ms = now;
    sim->moves++;
    return HOSTSIM_FIRST_HANDLE + (int64_t)(client - sim->clients);
}

static int64_t sys_recv(void *context, int handle, void *buffer, size_t cap) {
    hostsim *sim = context;
    hostsim_client *client = client_of(sim, handle);
    uint64_t now = hostsim_now_of(sim);
    uint32_t give;
    if (client == NULL || client->closed) return -EBADF;
    give = available(client, now) - client->taken;
    if (give == 0 && !broken(client, now) && !ended(client, now)) return -EAGAIN;
    sim->moves++;
    if (give == 0) return broken(client, now) ? -ECONNRESET : 0;
    if (give > cap) give = (uint32_t)cap;
    memcpy(buffer, client->request + client->taken, give);
    client->taken += give;
    return give;
}

static int64_t sys_send(void *context, int handle, const void *buffer, size_t len) {
    hostsim *sim = context;
    hostsim_client *client = client_of(sim, handle);
    uint32_t room;
    if (client == NULL || client->closed) return -EBADF;
    if (broken(client, hostsim_now_of(sim))) return -EPIPE;
    room = HOSTSIM_ANSWER_BYTES - client->answer_len;
    if (room == 0) return -EAGAIN;
    if (len > room) len = room;
    memcpy(client->answer + client->answer_len, buffer, len);
    client->answer_len += (uint32_t)len;
    sim->moves++;
    return (int64_t)len;
}

static void refuse_waiting(hostsim *sim, uint64_t now) {
    for (uint32_t index = 0; index < sim->client_count; index++) {
        if (waiting_at(&sim->clients[index], now)) sim->clients[index].refused = true;
    }
}

static int64_t sys_close(void *context, int handle) {
    hostsim *sim = context;
    hostsim_client *client = client_of(sim, handle);
    uint64_t now = hostsim_now_of(sim);
    sim->moves++;
    if (handle == HOSTSIM_LISTENER_HANDLE) {
        refuse_waiting(sim, now);
        return 0;
    }
    if (client == NULL) return -EBADF;
    client->closed = true;
    client->closes++;
    client->closed_ms = now;
    return 0;
}

static bool handle_ready(hostsim *sim, int handle, bool write) {
    hostsim_client *client = client_of(sim, handle);
    uint64_t now = hostsim_now_of(sim);
    if (handle == HOSTSIM_LISTENER_HANDLE) return next_waiting(sim, now) != NULL;
    if (client == NULL || client->closed) return true;
    if (write) return broken(client, now) || client->answer_len < HOSTSIM_ANSWER_BYTES;
    return readable(client, now);
}

static uint64_t sooner(uint64_t moment, uint64_t now, uint64_t next) {
    return moment > now && moment < next ? moment : next;
}

static uint64_t listener_next(const hostsim *sim, uint64_t now, uint64_t next) {
    for (uint32_t index = 0; index < sim->client_count; index++) {
        const hostsim_client *client = &sim->clients[index];
        if (!client->accepted && !client->refused) next = sooner(client->arrive_ms, now, next);
    }
    return next;
}

static uint64_t client_next(const hostsim_client *client, bool write, uint64_t now, uint64_t next) {
    if (!client->accepted || client->closed) return next;
    next = sooner(client->reset_ms, now, next);
    if (write) return next;
    next = sooner(client->end_ms, now, next);
    for (uint32_t index = 0; index < client->chunk_count; index++) next = sooner(client->chunks[index].at_ms, now, next);
    return next;
}

static uint32_t ready_count(hostsim *sim, const hostsim_watchset *set) {
    uint32_t ready = 0;
    for (size_t index = 0; index < set->count; index++) ready += handle_ready(sim, set->handles[index], set->write) ? 1u : 0u;
    return ready;
}

static uint64_t next_due(hostsim *sim, const hostsim_watchset *set, uint64_t now) {
    uint64_t next = UINT64_MAX;
    for (size_t index = 0; index < set->count; index++) {
        int handle = set->handles[index];
        const hostsim_client *client = client_of(sim, handle);
        if (handle == HOSTSIM_LISTENER_HANDLE) next = listener_next(sim, now, next);
        if (client != NULL) next = client_next(client, set->write, now, next);
    }
    return next;
}

static bool due_within(uint64_t moment, uint64_t after, uint64_t until) {
    return moment > after && moment <= until;
}

static bool client_changed(const hostsim_client *client, uint64_t after, uint64_t until) {
    bool changed = due_within(client->arrive_ms, after, until) || due_within(client->end_ms, after, until);
    changed = changed || due_within(client->reset_ms, after, until);
    for (uint32_t index = 0; index < client->chunk_count && !changed; index++) {
        changed = due_within(client->chunks[index].at_ms, after, until);
    }
    return changed;
}

static bool network_changed(const hostsim *sim, uint64_t after, uint64_t until) {
    for (uint32_t index = 0; index < sim->client_count; index++) {
        if (client_changed(&sim->clients[index], after, until)) return true;
    }
    return false;
}

static void note_wait(hostsim *sim, uint64_t began, uint32_t timeout_ms) {
    uint64_t now = hostsim_now_of(sim);
    bool early = now - began < timeout_ms;
    if (early && sim->moves == sim->moves_seen && !network_changed(sim, sim->last_wait_ms, now)) sim->idle_waits++;
    sim->last_wait_ms = now;
    sim->moves_seen = sim->moves;
}

static int64_t wait_on(hostsim *sim, const hostsim_watchset *set, uint32_t timeout_ms) {
    uint64_t began = hostsim_now_of(sim);
    uint32_t ready = ready_count(sim, set);
    if (ready == 0) {
        uint64_t next = next_due(sim, set, began);
        uint64_t step = next != UINT64_MAX && next - began <= timeout_ms ? next - began : timeout_ms;
        if (sim->settling && next == UINT64_MAX && hostsim_calm(sim)) step = 0;
        simclock_advance(&sim->clock, step);
        ready = ready_count(sim, set);
    }
    if (!sim->settling) note_wait(sim, began, timeout_ms);
    return ready;
}

static int64_t sys_wait_readable(void *context, const int *handles, size_t count, uint32_t timeout_ms) {
    hostsim_watchset set = {.handles = handles, .count = count, .write = false};
    return wait_on(context, &set, timeout_ms);
}

static int64_t sys_wait_fd(void *context, int handle, bool want_write, uint32_t timeout_ms) {
    hostsim_watchset set = {.handles = &handle, .count = 1, .write = want_write};
    return wait_on(context, &set, timeout_ms) > 0 ? 1 : 0;
}

static const plis_sys_t LISTENER_TABLE = {sys_socket, sys_reuse, sys_bind,  sys_listen,        sys_name,   sys_accept,
                                          sys_recv,   sys_send,  sys_close, sys_wait_readable, sys_wait_fd};

const plis_sys_t *hostsim_listener_table(void) {
    return &LISTENER_TABLE;
}

void hostsim_net_died(hostsim *sim) {
    uint64_t now = hostsim_now_of(sim);
    for (uint32_t index = 0; index < sim->client_count; index++) {
        hostsim_client *client = &sim->clients[index];
        if (client->accepted && !client->closed) {
            client->closed = true;
            client->dropped = true;
            client->closed_ms = now;
        }
    }
    refuse_waiting(sim, now);
}

bool hostsim_client_due(const hostsim *sim, uint32_t index) {
    const hostsim_client *client = &sim->clients[index];
    return client->arrive_ms <= hostsim_now_of(sim) && !client->closed && !client->refused;
}

uint32_t hostsim_idle_waits(const hostsim *sim) {
    return sim == NULL ? 0 : sim->idle_waits;
}
