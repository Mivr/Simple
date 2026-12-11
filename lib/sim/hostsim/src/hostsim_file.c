#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/src/hostsim_internal.h"

static const char FILE_NAME[] = "events.raw";

static simfs_t *simfs_of(hostsim *sim, uint8_t place) {
    if (place == HOSTSIM_PLACE_DATA) return &sim->data_fs;
    if (place == HOSTSIM_PLACE_BLOBS) return &sim->blob_fs;
    return place == HOSTSIM_PLACE_SECRETS ? &sim->secret_fs : NULL;
}

ports_kfs_t hostsim_files(hostsim *sim, uint8_t place) {
    if (sim == NULL) return (ports_kfs_t){NULL, NULL};
    if (place == HOSTSIM_PLACE_DATA) return sim->config.data;
    if (place == HOSTSIM_PLACE_BLOBS) return hostsim_blob_files(sim);
    return simfs_port(simfs_of(sim, place));
}

bool hostsim_fault(hostsim *sim, uint8_t place, const simfs_fault_t *fault) {
    simfs_t *files = sim == NULL ? NULL : simfs_of(sim, place);
    return files != NULL && simfs_fault(files, fault);
}

bool hostsim_place_dead(hostsim *sim, uint8_t place) {
    ports_kfs_t files = simfs_port(simfs_of(sim, place));
    uint64_t free_bytes = 0;
    return files.ctx != NULL && files.ops->free_bytes(files.ctx, &free_bytes) == PORTS_KFS_E_IO;
}

void hostsim_revive(hostsim *sim) {
    for (uint8_t place = HOSTSIM_PLACE_DATA; place <= HOSTSIM_PLACE_SECRETS; place++) {
        if (hostsim_place_dead(sim, place)) (void)simfs_revive(simfs_of(sim, place));
    }
}

static uint64_t data_free(hostsim *sim) {
    ports_kfs_t files = simfs_port(&sim->data_fs);
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return 0;
    return free_bytes;
}

void hostsim_room(hostsim *sim, uint64_t free_bytes) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_NO_SPACE, .arg = 0};
    uint64_t used;
    if (sim == NULL) return;
    (void)simfs_fault(&sim->data_fs, &(simfs_fault_t){.kind = SIMFS_FAULT_NONE, .arg = 0});
    used = HOSTSIM_DATA_BYTES - data_free(sim);
    fault.arg = used + free_bytes;
    (void)simfs_fault(&sim->data_fs, &fault);
}

uint64_t hostsim_push_mark(const root_config *root) {
    evhost_config hosting;
    if (root == NULL || root->host == NULL || root->host->application == NULL) return 0;
    hosting = *root->host;
    hosting.reserve_bytes = evhost_drain_bytes(&hosting);
    return root_push_mark(&hosting);
}

void hostsim_room_back(hostsim *sim) {
    if (sim != NULL) (void)simfs_fault(&sim->data_fs, &(simfs_fault_t){.kind = SIMFS_FAULT_NONE, .arg = 0});
}

const void *hostsim_state(const hostsim *sim, uint16_t system, const char *name, uint32_t *bytes) {
    uint16_t selector;
    if (bytes != NULL) *bytes = 0;
    if (sim == NULL || !sim->running || name == NULL || bytes == NULL) return NULL;
    selector = evhost_selector(&sim->memory.host, system, name);
    if (selector == EVHOST_NONE) return NULL;
    return evhost_state(&sim->memory.host, system, selector, bytes);
}

static const evhost_config *template_of(const hostsim *sim) {
    return sim->config.root->host;
}

static void records_args(hostsim *sim, rawfile_open_args *args) {
    memset(args, 0, sizeof *args);
    args->files = sim->config.data;
    args->random = simrng_port(&sim->random);
    args->name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    args->guard = &sim->guard;
    args->group_max = template_of(sim)->group_bytes;
    args->read_only = true;
    args->buffer = template_of(sim)->memory.bytes;
    args->buffer_bytes = (uint32_t)template_of(sim)->memory.size;
}

rawfile_rc hostsim_records(hostsim *sim, rawfile_visit_fn visit, void *context) {
    rawfile_open_args args;
    rawfile_opened opened;
    rawfile file;
    rawfile_rc result;
    if (sim == NULL || sim->running || visit == NULL) return RAWFILE_ARG;
    records_args(sim, &args);
    args.visit = visit;
    args.context = context;
    sim->guard.poisoned = false;
    result = rawfile_open(&file, &args, &opened);
    if (result == RAWFILE_OK) rawfile_close(&file);
    return result;
}

static void replay_config(hostsim *sim, evreplay_config *config) {
    const evhost_config *hosting = template_of(sim);
    memset(config, 0, sizeof *config);
    config->application = hosting->application;
    config->files = sim->config.data;
    config->file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    config->guard = &sim->guard;
    config->tables = hosting->tables;
    config->memory = hosting->memory.bytes;
    config->memory_bytes = hosting->memory.size;
    config->scratch = hosting->scratch;
    config->scratch_bytes = hosting->scratch_bytes;
    config->group_bytes = hosting->group_bytes;
    config->window_bytes = hosting->window_bytes;
    if (sim->memory.wiring.store_count == 0) return;
    config->blobs = blobs_window;
    config->blob_context = &sim->memory.stores;
}

evreplay_rc hostsim_replay(hostsim *sim, evreplay_report *report) {
    evreplay_config config;
    if (sim == NULL || sim->running || report == NULL) return EVREPLAY_ARG;
    replay_config(sim, &config);
    sim->guard.poisoned = false;
    return evreplay_run(&sim->replay, &config, report);
}

static ports_kfs_t blob_simfs(void *context) {
    hostsim *sim = context;
    return simfs_port(&sim->blob_fs);
}

static ports_kfs_err_t blob_read_all(void *context, core_str_t name, void *buf, size_t cap, size_t *count) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->read_all(files.ctx, name, buf, cap, count);
}

static ports_kfs_err_t blob_read_at(void *context, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *count) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->read_at(files.ctx, name, offset, buf, cap, count);
}

static ports_kfs_err_t blob_truncate(void *context, core_str_t name, uint64_t size) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->truncate(files.ctx, name, size);
}

static ports_kfs_err_t blob_replace(void *context, core_str_t name, const void *bytes, size_t count, uint16_t mode) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->replace(files.ctx, name, bytes, count, mode);
}

static ports_kfs_err_t blob_append_sync(void *context, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->append_sync(files.ctx, name, bytes, count);
}

static ports_kfs_err_t blob_list(void *context, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *count,
                                 bool *more) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->list(files.ctx, after, out, cap, count, more);
}

static ports_kfs_err_t blob_remove(void *context, core_str_t name) {
    ports_kfs_t files = blob_simfs(context);
    return files.ops->remove(files.ctx, name);
}

static ports_kfs_err_t blob_free_bytes(void *context, uint64_t *out) {
    hostsim *sim = context;
    ports_kfs_t files = blob_simfs(context);
    ports_kfs_err_t result = files.ops->free_bytes(files.ctx, out);
    if (result == PORTS_KFS_OK && out != NULL) *out += sim->config.blob_headroom;
    return result;
}

static const ports_kfs_ops_t blob_ops = {.read_all = blob_read_all,
                                         .read_at = blob_read_at,
                                         .truncate = blob_truncate,
                                         .replace = blob_replace,
                                         .append_sync = blob_append_sync,
                                         .list = blob_list,
                                         .remove = blob_remove,
                                         .free_bytes = blob_free_bytes};

ports_kfs_t hostsim_blob_files(hostsim *sim) {
    if (sim->config.blob_headroom == 0) return simfs_port(&sim->blob_fs);
    return (ports_kfs_t){&blob_ops, sim};
}
