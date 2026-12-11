#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static const char APPEND_FAILED[] = "appending to the event log failed; stopping so that a restart replays the log";

static uint32_t failed_push(const drv_inlet *inlet) {
    if (inlet->last_rc == EVHOST_OK || inlet->last_rc == EVHOST_FULL) return EVHOST_OK;
    return inlet->last_rc;
}

static uint32_t stop_cause(const root_memory *memory) {
    const drv_inlet *inlets[] = {&memory->clock.inlet, &memory->sockets.inlet, &memory->calls.inlet, &memory->stores.inlet,
                                 &memory->issuer_inlet};
    uint32_t result = memory->loop.host_rc;
    if (result != EVHOST_OK && result != EVHOST_NOT_OPEN) return result;
    for (size_t index = 0; index < sizeof inlets / sizeof inlets[0]; index++) {
        if (failed_push(inlets[index]) != EVHOST_OK) return failed_push(inlets[index]);
    }
    if (root_settings_stop_cause(memory) != EVHOST_OK) return root_settings_stop_cause(memory);
    return result;
}

static int32_t host_failed(const root_crew *crew) {
    uint32_t result = stop_cause(crew->memory);
    if (result == EVHOST_IO || result == EVHOST_NO_SPACE) {
        (void)root_fail(crew, APPEND_FAILED);
        return ROOT_EXIT_HOST;
    }
    (void)root_fail_on(crew, "the host stopped: ", core_str_from_cstr(root_host_rc_name(result)));
    return ROOT_EXIT_HOST;
}

static void say_space(const root_crew *crew, bool low) {
    evhost_space space;
    core_buf_t line;
    root_line_open(crew, &line);
    if (!low) {
        root_line_put(&line, "disk space recovered");
        root_line_say(crew, &line, true);
        return;
    }
    (void)evhost_space_read(&crew->memory->host, &space);
    root_line_put(&line, "low disk space: ");
    core_buf_put_u64(&line, space.free_bytes);
    root_line_put(&line, " bytes free, ");
    core_buf_put_u64(&line, space.push_mark);
    root_line_put(&line, " needed to take new requests; waiting");
    root_line_say(crew, &line, true);
}

static void space_note(const root_crew *crew, drvloop_rc result) {
    root_memory *memory = crew->memory;
    uint64_t now = crew->world->mono.ops->now_ms(crew->world->mono.ctx);
    if (result != DRVLOOP_LOW_SPACE) {
        if (memory->low_space) say_space(crew, false);
        memory->low_space = false;
        return;
    }
    if (!memory->low_space || now < memory->low_said_ms || now - memory->low_said_ms >= ROOT_LOW_SPACE_EVERY_MS) {
        say_space(crew, true);
        memory->low_said_ms = now;
    }
    memory->low_space = true;
}

int32_t root_turn_one(const root_crew *crew) {
    drvloop_rc result;
    if (crew->world->stopping(crew->world->context)) return ROOT_EXIT_OK;
    if (drv_inlet_retry(&crew->memory->issuer_inlet) == DRV_STOPPED) return host_failed(crew);
    if (!root_settings_retry(crew->memory)) return host_failed(crew);
    result = drvloop_turn(&crew->memory->loop);
    if (result != DRVLOOP_OK && result != DRVLOOP_LOW_SPACE) return host_failed(crew);
    space_note(crew, result);
    return ROOT_GOING;
}

static int32_t listen_now(const root_crew *crew) {
    root_memory *memory = crew->memory;
    uint16_t port = memory->args.port;
    plis_rc_t result = plis_listen(crew->world->listener, &port);
    core_buf_t line;
    if (result == PLIS_INUSE) return root_fail(crew, "cannot listen on 127.0.0.1: the port is in use");
    if (result != PLIS_OK) return root_fail(crew, "cannot listen on 127.0.0.1: the bind failed");
    memory->listening = true;
    if (!core_buf_init(&line, memory->line, sizeof memory->line)) return ROOT_EXIT_FAILED;
    root_line_put(&line, "serving http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, memory->path);
    root_line_put(&line, ", events replayed ");
    core_buf_put_u64(&line, memory->report.records);
    root_line_put(&line, ", torn bytes cut ");
    core_buf_put_u64(&line, memory->report.torn_bytes);
    root_line_say(crew, &line, false);
    return ROOT_GOING;
}

int32_t root_serve_all(const root_crew *crew) {
    int32_t code = listen_now(crew);
    while (code == ROOT_GOING) code = root_turn_one(crew);
    return code;
}

static void wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) cursor[index] = 0;
}

static void say_dropped(const root_crew *crew) {
    core_buf_t line;
    if (crew->memory->dropped == 0) return;
    root_line_open(crew, &line);
    root_line_put(&line, "dropped ");
    core_buf_put_u64(&line, crew->memory->dropped);
    root_line_say(crew, &line, false);
}

int32_t root_exit(const root_crew *crew, int32_t code) {
    root_memory *memory = crew->memory;
    const root_world *world = crew->world;
    say_dropped(crew);
    secrets_forget(&memory->store);
    wipe(&memory->access, sizeof memory->access);
    wipe(memory->why, sizeof memory->why);
    evhost_close(&memory->host);
    if (memory->listening) (void)plis_close(world->listener);
    if (memory->locked) (void)world->lock.ops->release(world->lock.ctx);
    memory->listening = false;
    memory->locked = false;
    return code;
}
