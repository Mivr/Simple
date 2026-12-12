#include <string.h>

#include "tools/bench/phase3/phase3_new.h"

static const char file_name[] = "events.raw";
static const char lock_key[] = "events.raw.lock";

core_str_t phase3_file_name(void) {
    return (core_str_t){file_name, sizeof file_name - 1u};
}

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    phase3_replay_room *room = context;
    (void)key;
    (void)deadline;
    if (room->held) {
        return PORTS_LOCK_E_HELD;
    }
    room->held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    phase3_replay_room *room = context;
    if (!room->held) {
        return PORTS_LOCK_E_NOT_HELD;
    }
    room->held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const phase3_replay_room *room = context;
    return room->held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static bool take_delivery(void *context, const evhost_delivery *delivery) {
    (void)context;
    return delivery != NULL;
}

static bool load(phase3_replay_room *room, core_str_t file) {
    size_t need = simfs_storage_bytes(PHASE3_FILES, PHASE3_DATA_BYTES);
    ports_kfs_t port;
    if (need == 0 || need > sizeof room->storage || file.len > PHASE3_DATA_BYTES / 2u) {
        return false;
    }
    if (!simfs_init(&room->files, room->storage, need, PHASE3_FILES, PHASE3_DATA_BYTES)) {
        return false;
    }
    port = simfs_port(&room->files);
    return file.len == 0 || port.ops->append_sync(port.ctx, phase3_file_name(), file.ptr, file.len) == PORTS_KFS_OK;
}

static void replay_config(phase3_replay_room *room) {
    evreplay_config *config = &room->replaying;
    memset(config, 0, sizeof *config);
    config->application = club_host.application;
    config->files = simfs_port(&room->files);
    config->file_name = phase3_file_name();
    config->guard = &room->guard;
    config->tables = club_host.tables;
    config->memory = club_host.memory.bytes;
    config->memory_bytes = club_host.memory.size;
    config->scratch = club_host.scratch;
    config->scratch_bytes = club_host.scratch_bytes;
    config->group_bytes = club_host.group_bytes;
    config->window_bytes = club_host.window_bytes;
    config->fold_only = room->pass == PHASE3_FOLD_ONLY;
    config->verify_from = room->verify_from;
    config->verify_to = room->verify_to;
}

static void host_config(phase3_replay_room *room) {
    evhost_config *config = &room->hosting;
    memcpy(config, &club_host, sizeof *config);
    config->files = simfs_port(&room->files);
    config->file_name = phase3_file_name();
    config->lock.ops = &lock_ops;
    config->lock.ctx = room;
    config->lock_key.ptr = lock_key;
    config->lock_key.len = sizeof lock_key - 1u;
    config->wall = simclock_wall_port(&room->clock);
    config->random = simrng_port(&room->random);
    config->outlet.context = NULL;
    config->outlet.deliver = take_delivery;
    config->guard = &room->guard;
    config->refusal_limit = PHASE3_REFUSAL_LIMIT;
    config->reserve_bytes = room->drain;
}

static bool replay_once(phase3_replay_room *room) {
    replay_config(room);
    room->guard.poisoned = false;
    room->result = (int)evreplay_run(&room->replay, &room->replaying, &room->replayed);
    room->records = room->replayed.records;
    return room->result == (int)EVREPLAY_SAME;
}

static bool truncate_back(phase3_replay_room *room) {
    ports_kfs_t port = simfs_port(&room->files);
    return port.ops->truncate(port.ctx, phase3_file_name(), room->bytes) == PORTS_KFS_OK;
}

static bool refold_once(phase3_replay_room *room) {
    host_config(room);
    simclock_init(&room->clock, 1);
    simclock_wall_set(&room->clock, PHASE3_OPEN_TIME, 0);
    simrng_seed(&room->random, PHASE3_RANDOM_SEED);
    room->guard.poisoned = false;
    room->held = false;
    room->result = (int)evhost_open(&room->host, &room->hosting, &room->hosted);
    room->records = room->hosted.records;
    evhost_close(&room->host);
    return truncate_back(room) && room->result == (int)EVHOST_OK;
}

bool phase3_replay_run(phase3_replay_room *room, core_str_t file, phase3_pass pass, uint32_t rounds) {
    bool (*const once)(phase3_replay_room *room) = pass == PHASE3_REFOLD ? refold_once : replay_once;
    bool fine;
    room->pass = pass;
    room->rounds = rounds;
    room->bytes = file.len;
    room->drain = phase3_marks_of().drain;
    room->records = 0;
    room->result = 0;
    fine = rounds <= PHASE3_ROUNDS_MAX && load(room, file);
    for (uint32_t round = 0; round < rounds && fine; round++) {
        fine = once(room);
    }
    return fine;
}

bool phase3_replay_print(const phase3_replay_room *room, core_buf_t *out) {
    static const char *const passes[] = {"verify", "fold", "refold"};
    core_buf_put_str(out, core_str_from_cstr("replay "));
    core_buf_put_str(out, core_str_from_cstr(passes[room->pass % 3u]));
    core_buf_put_str(out, core_str_from_cstr(" rounds "));
    core_buf_put_u64(out, room->rounds);
    core_buf_put_str(out, core_str_from_cstr(" bytes "));
    core_buf_put_u64(out, room->bytes);
    core_buf_put_str(out, core_str_from_cstr(" records "));
    core_buf_put_u64(out, room->records);
    core_buf_put_str(out, core_str_from_cstr(" result "));
    core_buf_put_u64(out, (uint64_t)(uint32_t)room->result);
    core_buf_put_char(out, '\n');
    return !core_buf_overflow(out);
}
