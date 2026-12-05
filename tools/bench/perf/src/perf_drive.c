#include <string.h>

#include "tools/bench/perf/perf.h"
#include "tools/bench/perf/src/perf_internal.h"
#include "tools/parity/new/src/new_internal.h"

static perf_counts probe_now(const perf_drive_room *room) {
    if (room->probe.read == NULL) {
        return (perf_counts){0, 0, 0};
    }
    return room->probe.read(room->probe.context);
}

static void add_since(perf_counts *total, perf_counts now, perf_counts before) {
    total->fsyncs += now.fsyncs - before.fsyncs;
    total->writes += now.writes - before.writes;
    total->written += now.written - before.written;
}

static void recycle(hostsim *sim) {
    for (uint32_t client = 1; client <= sim->client_count; client++) {
        if (!hostsim_settled(sim, client)) {
            return;
        }
    }
    sim->client_count = 0;
}

static perf_rc settle(perf_drive_room *room, uint32_t client) {
    hostsim *sim = &room->runner.sim;
    uint64_t turns = 0;
    while (!hostsim_settled(sim, client)) {
        if (turns >= PERF_TURNS_MOST || hostsim_turn(sim) != HOSTSIM_RUNNING) {
            return PERF_E_SETTLE;
        }
        turns++;
    }
    room->report.turns += turns;
    return PERF_OK;
}

static bool answered_error(parity_new_runner *runner, uint32_t client) {
    core_str_t answer = hostsim_answer_of(&runner->sim, client);
    if (!core_arena_init(&runner->arena, runner->json_memory, sizeof runner->json_memory) ||
        !core_buf_init(&runner->text, runner->text_room, sizeof runner->text_room)) {
        return true;
    }
    return parity_new_reply(answer, true, &runner->arena, &runner->text);
}

static perf_rc post_call(perf_drive_room *room, const case_step *step, uint32_t *client) {
    parity_new_runner *runner = &room->runner;
    core_buf_t out;
    if (!core_buf_init(&out, runner->request, sizeof runner->request) || !perf_request_build(runner, &step->call, &out) ||
        core_buf_len(&out) > HOSTSIM_REQUEST_BYTES) {
        return PERF_E_REQUEST;
    }
    *client = hostsim_client_at(&runner->sim, hostsim_now(&runner->sim), runner->request, (uint32_t)core_buf_len(&out));
    return *client == 0 ? PERF_E_SETTLE : PERF_OK;
}

static uint32_t batch_of(const perf_drive_room *room, const case_file *file, uint32_t first) {
    uint32_t most = room->together == 0 ? 1u : room->together;
    uint32_t count = 0;
    while (count < most && count < PERF_TOGETHER_MOST && first + count < file->step_count &&
           file->step[first + count].kind == CASE_CALL) {
        count++;
    }
    return count;
}

static perf_rc settle_batch(perf_drive_room *room, uint32_t count) {
    perf_rc result = PERF_OK;
    for (uint32_t index = 0; index < count && result == PERF_OK; index++) {
        result = settle(room, room->clients[index]);
        if (result == PERF_OK) {
            room->report.calls++;
            room->report.errors += answered_error(&room->runner, room->clients[index]) ? 1u : 0u;
        }
    }
    return result;
}

static perf_rc call_batch(perf_drive_room *room, const case_file *file, uint32_t first, uint32_t count) {
    perf_counts before = probe_now(room);
    uint64_t began = hostsim_now(&room->runner.sim);
    perf_rc result = PERF_OK;
    recycle(&room->runner.sim);
    for (uint32_t index = 0; index < count && result == PERF_OK; index++) {
        new_move_clock(&room->runner, file->step[first + index].time);
        result = post_call(room, &file->step[first + index], &room->clients[index]);
    }
    result = result == PERF_OK ? settle_batch(room, count) : result;
    room->report.sim_ms += hostsim_now(&room->runner.sim) - began;
    add_since(&room->report.calls_counts, probe_now(room), before);
    return result;
}

static perf_rc ticks_step(perf_drive_room *room, const case_step *step) {
    perf_counts before = probe_now(room);
    parity_new_rc result = new_ticks(&room->runner, step->ticks);
    room->report.ticks += step->ticks;
    add_since(&room->report.ticks_counts, probe_now(room), before);
    return result == PARITY_NEW_OK ? PERF_OK : PERF_E_STEP;
}

static perf_rc run_steps(perf_drive_room *room, const case_file *file) {
    perf_rc result = PERF_OK;
    uint32_t index = 0;
    while (index < file->step_count && result == PERF_OK) {
        uint32_t count = batch_of(room, file, index);
        if (count > 0) {
            result = call_batch(room, file, index, count);
            index += count;
            continue;
        }
        new_move_clock(&room->runner, file->step[index].time);
        result = file->step[index].kind == CASE_TICKS ? ticks_step(room, &file->step[index]) : PERF_E_STEP;
        index++;
    }
    return result;
}

static parity_new_rc start_host(perf_drive_room *room, int64_t now) {
    parity_new_runner *runner = &room->runner;
    hostsim_config config = {.root = room->root, .data = runner->files};
    if (room->root == NULL) {
        return new_start(runner, now);
    }
    if (!hostsim_init(&runner->sim, &config)) {
        return PARITY_NEW_E_OPEN;
    }
    hostsim_wall_set(&runner->sim, now);
    runner->case_now = now;
    if (new_serve_keys(runner) != PARITY_NEW_OK || hostsim_start(&runner->sim) != HOSTSIM_RUNNING) {
        return PARITY_NEW_E_OPEN;
    }
    return new_settle(runner);
}

perf_rc perf_drive_run(perf_drive_room *room, ports_kfs_t files, const case_file *file) {
    perf_rc result = PERF_OK;
    perf_counts before;
    if (room == NULL || files.ops == NULL || file == NULL || file->step_count == 0 || file->step_count > CASE_STEPS) {
        return PERF_E_ARG;
    }
    parity_new_prepare(&room->runner, files, (parity_new_bodies){NULL, NULL});
    room->runner.file = file;
    memset(&room->report, 0, sizeof room->report);
    before = probe_now(room);
    if (start_host(room, file->step[0].time) != PARITY_NEW_OK) {
        return PERF_E_START;
    }
    add_since(&room->report.start, probe_now(room), before);
    result = run_steps(room, file);
    return result != PERF_OK || new_stop(&room->runner) == PARITY_NEW_OK ? result : PERF_E_STOP;
}
