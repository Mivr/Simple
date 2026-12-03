#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"

static const char APPEND_FAILED[] = "appending to the event log failed; stopping so that a restart replays the log";

static bool application_sound(const ev_application *application, uint16_t front) {
    return application != NULL && application->systems != NULL && front < application->system_count &&
           application->systems[front] != NULL;
}

static bool config_sound(const root_config *config) {
    if (config == NULL || config->program == NULL || config->program[0] == '\0' || config->host == NULL) return false;
    if (!application_sound(config->host->application, config->front)) return false;
    if (config->binding_count > 0 && config->bindings == NULL) return false;
    return config->keys_selector != NULL && config->endpoints_selector != NULL;
}

static bool world_sound(const root_world *world) {
    if (world == NULL || world->open == NULL || world->say == NULL || world->stopping == NULL) return false;
    if (world->lock.ops == NULL || world->mono.ops == NULL || world->listener == NULL) return false;
    return world->transport.exchange != NULL;
}

static int usage(root_job *job) {
    core_buf_t line;
    if (!core_buf_init(&line, job->memory->line, sizeof job->memory->line)) return ROOT_EXIT_USAGE;
    root_line_put(&line, "usage: ");
    root_line_put(&line, job->config->program);
    root_line_put(&line, " serve --dir D --port P [--origin O]... [--credentials PATH]");
    root_line_say(job, &line, true);
    return ROOT_EXIT_USAGE;
}

static evhost_rc failed_push(const drv_inlet *inlet) {
    if (inlet->last_rc == EVHOST_OK || inlet->last_rc == EVHOST_FULL) return EVHOST_OK;
    return (evhost_rc)inlet->last_rc;
}

static evhost_rc stop_cause(root_memory *memory) {
    const drv_inlet *inlets[] = {&memory->sockets.inlet, &memory->calls.inlet, &memory->stores.inlet, &memory->issuer_inlet};
    evhost_rc result = memory->loop.host_rc;
    if (result != EVHOST_OK && result != EVHOST_NOT_OPEN) return result;
    for (size_t index = 0; index < sizeof inlets / sizeof inlets[0]; index++) {
        if (failed_push(inlets[index]) != EVHOST_OK) return failed_push(inlets[index]);
    }
    return result;
}

static int host_failed(root_job *job) {
    evhost_rc result = stop_cause(job->memory);
    if (result == EVHOST_IO || result == EVHOST_NO_SPACE) {
        (void)root_fail(job, APPEND_FAILED);
        return ROOT_EXIT_HOST;
    }
    (void)root_fail_on(job, "the host stopped: ", core_str_from_cstr(root_host_rc_name(result)));
    return ROOT_EXIT_HOST;
}

static void say_space(root_job *job, bool low) {
    evhost_space space;
    core_buf_t line;
    root_line_open(job, &line);
    if (!low) {
        root_line_put(&line, "disk space recovered");
        root_line_say(job, &line, true);
        return;
    }
    (void)evhost_space_read(&job->memory->host, &space);
    root_line_put(&line, "low disk space: ");
    core_buf_put_u64(&line, space.free_bytes);
    root_line_put(&line, " bytes free, ");
    core_buf_put_u64(&line, space.push_mark);
    root_line_put(&line, " needed to take new requests; waiting");
    root_line_say(job, &line, true);
}

void root_space_note(root_job *job, drvloop_rc result) {
    root_memory *memory = job->memory;
    uint64_t now = job->world->mono.ops->now_ms(job->world->mono.ctx);
    if (result != DRVLOOP_LOW_SPACE) {
        if (memory->low_space) say_space(job, false);
        memory->low_space = false;
        return;
    }
    if (!memory->low_space || now < memory->low_said_ms || now - memory->low_said_ms >= ROOT_LOW_SPACE_EVERY_MS) {
        say_space(job, true);
        memory->low_said_ms = now;
    }
    memory->low_space = true;
}

int root_turn(root_job *job) {
    drvloop_rc result;
    if (job->world->stopping(job->world->context)) return ROOT_EXIT_OK;
    if (drv_inlet_retry(&job->memory->issuer_inlet) == DRV_STOPPED) return host_failed(job);
    result = drvloop_turn(&job->memory->loop);
    if (result != DRVLOOP_OK && result != DRVLOOP_LOW_SPACE) return host_failed(job);
    root_space_note(job, result);
    return ROOT_GOING;
}

static int listen_now(root_job *job) {
    root_memory *memory = job->memory;
    uint16_t port = memory->args.port;
    plis_rc_t result = plis_listen(job->world->listener, &port);
    core_buf_t line;
    if (result == PLIS_INUSE) return root_fail(job, "cannot listen on 127.0.0.1: the port is in use");
    if (result != PLIS_OK) return root_fail(job, "cannot listen on 127.0.0.1: the bind failed");
    memory->listening = true;
    if (!core_buf_init(&line, memory->line, sizeof memory->line)) return ROOT_EXIT_FAILED;
    root_line_put(&line, "serving http://127.0.0.1:");
    core_buf_put_u64(&line, port);
    root_line_put(&line, memory->path);
    root_line_put(&line, ", events replayed ");
    core_buf_put_u64(&line, memory->report.records);
    root_line_put(&line, ", torn bytes cut ");
    core_buf_put_u64(&line, memory->report.torn_bytes);
    root_line_say(job, &line, false);
    return ROOT_GOING;
}

int root_serve(root_job *job) {
    int code = listen_now(job);
    while (code == ROOT_GOING) code = root_turn(job);
    return code;
}

static void wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) cursor[index] = 0;
}

static void say_dropped(root_job *job) {
    core_buf_t line;
    if (job->memory->dropped == 0) return;
    root_line_open(job, &line);
    root_line_put(&line, "dropped ");
    core_buf_put_u64(&line, job->memory->dropped);
    root_line_say(job, &line, false);
}

static int finish(root_job *job, int code) {
    root_memory *memory = job->memory;
    const root_world *world = job->world;
    say_dropped(job);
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

static int begin(root_job *job, const root_words *words) {
    int code;
    if (!root_args_parse(words, &job->memory->args)) return usage(job);
    code = root_load(job);
    if (code == ROOT_GOING) code = root_access_check(job);
    if (code == ROOT_GOING) code = root_start_check(job);
    return code;
}

int root_run(const root_world *world, root_memory *memory, const root_config *config, const root_words *words) {
    root_job job = {.world = world, .memory = memory, .config = config};
    int code;
    if (memory == NULL || !world_sound(world)) return ROOT_EXIT_FAILED;
    memset(memory, 0, sizeof *memory);
    if (!config_sound(config)) {
        world->say(world->context, true, core_str_from_cstr("root: the root configuration is invalid"));
        return ROOT_EXIT_FAILED;
    }
    code = begin(&job, words);
    if (code == ROOT_GOING) code = root_start(&job);
    if (code == ROOT_GOING) code = root_serve(&job);
    return finish(&job, code);
}
