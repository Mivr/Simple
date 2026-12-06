#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootserve/rootserve.h"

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

static int32_t open_data(const root_crew *crew) {
    const root_world *world = crew->world;
    root_memory *memory = crew->memory;
    core_str_t dir = core_str_from_cstr(memory->args.dir);
    if (!world->open(world->context, ROOT_PLACE_DATA, memory->args.dir, &memory->data)) {
        return root_fail_on(crew, "cannot open the data directory: ", dir);
    }
    return ROOT_GOING;
}

static int32_t take_lock(const root_crew *crew) {
    const root_world *world = crew->world;
    root_memory *memory = crew->memory;
    core_str_t key;
    ports_lock_err_t taken;
    if (!path_with(memory->lock_key, memory->args.dir, LOCK_SUFFIX)) {
        return root_fail(crew, "the data directory name is too long");
    }
    key = core_str_from_cstr(memory->lock_key);
    taken = world->lock.ops->acquire(world->lock.ctx, key, ROOT_LOCK_DEADLINE);
    memory->locked = taken == PORTS_LOCK_OK;
    if (taken == PORTS_LOCK_E_BUSY) return root_fail_on(crew, "another server is already running on ", key);
    if (!memory->locked) return root_fail_on(crew, "cannot take the lock ", key);
    return ROOT_GOING;
}

static int32_t open_blobs(const root_crew *crew) {
    const root_world *world = crew->world;
    root_memory *memory = crew->memory;
    if (!path_with(memory->path, memory->args.dir, BLOBS_SUFFIX) ||
        !world->open(world->context, ROOT_PLACE_BLOBS, memory->path, &memory->blob_files)) {
        return root_fail_on(crew, "cannot open the blob directory: ", core_str_from_cstr(memory->path));
    }
    return ROOT_GOING;
}

int32_t root_places_open(const root_crew *crew) {
    int32_t code = open_data(crew);
    if (code == ROOT_GOING) code = take_lock(crew);
    if (code == ROOT_GOING) code = open_blobs(crew);
    return code;
}

void root_hosting_prepare(const root_crew *crew, const evhost_config *template) {
    root_memory *memory = crew->memory;
    evhost_config *hosting = &memory->hosting;
    *hosting = *template;
    hosting->files = memory->data;
    hosting->file_name = (core_str_t){FILE_NAME, sizeof FILE_NAME - 1u};
    hosting->lock = root_hold_port(&memory->hold, crew->world->lock);
    hosting->lock_key = core_str_from_cstr(memory->lock_key);
    hosting->wall = crew->world->wall;
    hosting->random = crew->world->random;
    hosting->outlet = (evhost_outlet){.context = &memory->loop, .deliver = drvloop_deliver};
    hosting->guard = &memory->guard;
    hosting->refusal_limit = ROOT_REFUSAL_LIMIT;
    hosting->reserve_bytes = evhost_drain_bytes(hosting);
    memory->push_mark = root_push_mark(hosting);
}

static uint64_t sum_of(uint64_t left, uint64_t right) {
    return left > UINT64_MAX - right ? UINT64_MAX : left + right;
}

uint64_t root_push_mark(const evhost_config *hosting) {
    const ev_application *application = hosting->application;
    uint64_t slack = 2u * (uint64_t)hosting->block_bytes;
    uint64_t group = sum_of((uint64_t)hosting->group_bytes + RAWFILE_COMMIT_BYTES, slack);
    uint64_t floor = sum_of(sum_of(RAWFILE_CUT_HEAD_BYTES, group), RAWFILE_FIRST_GROUP_MAX + slack);
    for (uint16_t index = 0; index < application->system_count; index++) {
        floor = sum_of(floor, (uint64_t)application->systems[index]->step_bytes + RAWFILE_COMMIT_BYTES + slack);
    }
    return sum_of(sum_of(floor, group), hosting->reserve_bytes);
}
