#include <string.h>

#include "lib/rt/dlog/dlog.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/club/base/kit/kit.h"
#include "tools/parity/keys/other_jwks.h"
#include "tools/parity/old/tests/oldkit.h"

enum { KIT_FILES = 8, KIT_DATA = 16777216, KIT_STORE = KIT_DATA + 65536, KIT_TRANSCRIPT = 4194304, KIT_WHY = 1024 };

static parity_old_runner runner;
static case_file file;
static simfs_t sim;
static _Alignas(16) unsigned char store[KIT_STORE];
static char transcript_room[KIT_TRANSCRIPT];
static core_buf_t transcript;
static char line_room[OLDKIT_LINE_BYTES];
static char why_room[KIT_WHY];
static const char empty_keys[] = "{\"keys\":[]}";

static bool read_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    if (core_str_eq(path, core_str_from_cstr("other_jwks.json"))) {
        core_buf_put(into, parity_other_jwks, parity_other_jwks_len);
        return true;
    }
    if (core_str_eq(path, core_str_from_cstr("empty_keys.json"))) {
        core_buf_put_str(into, core_str_from_cstr(empty_keys));
        return true;
    }
    return false;
}

parity_old_runner *oldkit_runner(void) {
    return &runner;
}

bool oldkit_fresh_files(void) {
    size_t need = simfs_storage_bytes(KIT_FILES, KIT_DATA);
    return need != 0 && need <= sizeof store && simfs_init(&sim, store, need, KIT_FILES, KIT_DATA);
}

ports_kfs_t oldkit_files(void) {
    return simfs_port(&sim);
}

void oldkit_prepare(void) {
    parity_old_prepare(&runner, simfs_port(&sim), (parity_old_bodies){NULL, read_body});
}

parity_old_rc oldkit_run_again(const char *text) {
    core_buf_t why;
    oldkit_prepare();
    if (!core_buf_init(&why, why_room, sizeof why_room) || !core_buf_init(&transcript, transcript_room, sizeof transcript_room) ||
        case_read(&file, core_str_from_cstr(text), &why) != CASE_OK) {
        return PARITY_OLD_E_ARG;
    }
    return parity_old_run(&runner, &file, &transcript);
}

parity_old_rc oldkit_run(const char *text) {
    if (!oldkit_fresh_files()) {
        return PARITY_OLD_E_ARG;
    }
    return oldkit_run_again(text);
}

const char *oldkit_transcript(void) {
    return core_buf_cstr(&transcript);
}

const char *oldkit_line(uint32_t step) {
    core_str_t rest = core_buf_str(&transcript);
    core_str_t line;
    core_str_t tail;
    uint32_t index = 0;
    memset(line_room, 0, sizeof line_room);
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &tail)) {
        if (index == step && line.len < sizeof line_room) {
            memcpy(line_room, line.ptr, line.len);
            return line_room;
        }
        rest = tail;
        index++;
    }
    return line_room;
}

bool oldkit_line_starts(uint32_t step, const char *start) {
    return strncmp(oldkit_line(step), start, strlen(start)) == 0;
}

bool oldkit_line_holds(uint32_t step, const char *needle) {
    return strstr(oldkit_line(step), needle) != NULL;
}

size_t oldkit_log_bytes(void) {
    ports_kfs_t files = simfs_port(&sim);
    size_t length = 0;
    if (files.ops->read_all(files.ctx, app_log_name(), NULL, 0, &length) == PORTS_KFS_E_NOT_FOUND) {
        return 0;
    }
    return length;
}

static bool called_time(ports_kfs_t files, uint64_t offset, int64_t *time) {
    ev_t record;
    club_called_t called;
    size_t length = 0;
    if (files.ops->read_at(files.ctx, app_log_name(), offset, &record, sizeof record, &length) != PORTS_KFS_OK ||
        length != sizeof record || record.h.type != CLUB_CALLED) {
        return false;
    }
    memcpy(&called, record.p.b, sizeof called);
    *time = called.now_utc;
    return true;
}

size_t oldkit_called_times(int64_t *times, size_t capacity) {
    ports_kfs_t files = simfs_port(&sim);
    size_t bytes = oldkit_log_bytes();
    size_t count = 0;
    for (uint64_t offset = DLOG_HDR_BYTES; offset + DLOG_REC_BYTES <= bytes && count < capacity; offset += DLOG_REC_BYTES) {
        if (called_time(files, offset, &times[count])) {
            count++;
        }
    }
    return count;
}
