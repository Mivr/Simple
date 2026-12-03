#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"

static const char FILE_NAME[] = "events.raw";
static const char LOCK_SUFFIX[] = "/events.raw.lock";
static const char BLOBS_SUFFIX[] = "/blobs";

static bool path_with(char *into, const char *dir, const char *suffix) {
    size_t dir_len = strlen(dir);
    size_t suffix_len = strlen(suffix);
    if (dir_len > ROOT_WORD_MAX || dir_len + suffix_len >= ROOT_PATH_BYTES) return false;
    memcpy(into, dir, dir_len);
    memcpy(into + dir_len, suffix, suffix_len + 1u);
    return true;
}

static int open_data(root_job *job) {
    const root_world *world = job->world;
    root_memory *memory = job->memory;
    core_str_t dir = core_str_from_cstr(memory->args.dir);
    if (!world->open(world->context, ROOT_PLACE_DATA, memory->args.dir, &memory->data)) {
        return root_fail_on(job, "cannot open the data directory: ", dir);
    }
    return ROOT_GOING;
}

static int take_lock(root_job *job) {
    const root_world *world = job->world;
    root_memory *memory = job->memory;
    core_str_t key;
    ports_lock_err_t taken;
    if (!path_with(memory->lock_key, memory->args.dir, LOCK_SUFFIX)) return root_fail(job, "the data directory name is too long");
    key = core_str_from_cstr(memory->lock_key);
    taken = world->lock.ops->acquire(world->lock.ctx, key, ROOT_LOCK_DEADLINE);
    memory->locked = taken == PORTS_LOCK_OK;
    if (taken == PORTS_LOCK_E_BUSY) return root_fail_on(job, "another server is already running on ", key);
    if (!memory->locked) return root_fail_on(job, "cannot take the lock ", key);
    return ROOT_GOING;
}

static int open_blobs(root_job *job) {
    const root_world *world = job->world;
    root_memory *memory = job->memory;
    if (!path_with(memory->path, memory->args.dir, BLOBS_SUFFIX) ||
        !world->open(world->context, ROOT_PLACE_BLOBS, memory->path, &memory->blob_files)) {
        return root_fail_on(job, "cannot open the blob directory: ", core_str_from_cstr(memory->path));
    }
    return ROOT_GOING;
}

static void prepare_hosting(root_job *job) {
    root_memory *memory = job->memory;
    evhost_config *hosting = &memory->hosting;
    *hosting = *job->config->host;
    hosting->files = memory->data;
    hosting->file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    hosting->lock = root_hold_port(&memory->hold, job->world->lock);
    hosting->lock_key = core_str_from_cstr(memory->lock_key);
    hosting->wall = job->world->wall;
    hosting->random = job->world->random;
    hosting->outlet = (evhost_outlet){.context = &memory->loop, .deliver = drvloop_deliver};
    hosting->guard = &memory->guard;
    hosting->refusal_limit = ROOT_REFUSAL_LIMIT;
    hosting->reserve_bytes = root_drain_bound(hosting->application);
    memory->push_mark = root_push_mark(hosting);
}

int root_start(root_job *job) {
    int code = root_wire(job);
    if (code == ROOT_GOING) code = open_data(job);
    if (code == ROOT_GOING) code = take_lock(job);
    if (code == ROOT_GOING) code = open_blobs(job);
    if (code != ROOT_GOING) return code;
    prepare_hosting(job);
    code = root_drivers_init(job);
    if (code == ROOT_GOING) code = root_open(job);
    if (code == ROOT_GOING) code = root_outlets_bound(job);
    if (code == ROOT_GOING) code = root_settle(job);
    return code;
}
