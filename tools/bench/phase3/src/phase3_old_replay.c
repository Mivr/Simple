#include <string.h>

#include "tools/bench/phase3/phase3_old.h"

static bool stop_at_the_first_line(void *context, core_str_t text) {
    (void)context;
    (void)text;
    return false;
}

static bool load(phase3_old_room *room, core_str_t log) {
    size_t need = simfs_storage_bytes(PHASE3_OLD_FILES, PHASE3_OLD_DATA_BYTES);
    ports_kfs_t port;
    if (need == 0 || need > sizeof room->storage || log.len > PHASE3_OLD_DATA_BYTES / 2u) {
        return false;
    }
    if (!simfs_init(&room->files, room->storage, need, PHASE3_OLD_FILES, PHASE3_OLD_DATA_BYTES)) {
        return false;
    }
    port = simfs_port(&room->files);
    return log.len == 0 || port.ops->append_sync(port.ctx, app_log_name(), log.ptr, log.len) == PORTS_KFS_OK;
}

static bool replay_once(phase3_old_room *room) {
    dump_old_config config = {&room->hub, room->memory, sizeof room->memory, simfs_port(&room->files),
                              {NULL, stop_at_the_first_line}, &room->writer};
    dump_old_rc result = dump_old_run(&config, &room->report);
    return (result == DUMP_OLD_OK || result == DUMP_OLD_SINK) && room->report.log == DLOG_OK;
}

bool phase3_old_replay(phase3_old_room *room, core_str_t log, uint32_t rounds) {
    bool fine;
    room->rounds = rounds;
    room->bytes = log.len;
    memset(&room->report, 0, sizeof room->report);
    fine = rounds <= PHASE3_OLD_ROUNDS_MAX && load(room, log);
    for (uint32_t round = 0; round < rounds && fine; round++) {
        fine = replay_once(room);
    }
    return fine;
}

bool phase3_old_print(const phase3_old_room *room, core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr("replay old rounds "));
    core_buf_put_u64(out, room->rounds);
    core_buf_put_str(out, core_str_from_cstr(" bytes "));
    core_buf_put_u64(out, room->bytes);
    core_buf_put_str(out, core_str_from_cstr(" records "));
    core_buf_put_u64(out, room->report.events);
    core_buf_put_str(out, core_str_from_cstr(" torn "));
    core_buf_put_u64(out, room->report.torn_bytes);
    core_buf_put_str(out, core_str_from_cstr(" result "));
    core_buf_put_u64(out, (uint64_t)room->report.result);
    core_buf_put_char(out, '\n');
    return !core_buf_overflow(out);
}
