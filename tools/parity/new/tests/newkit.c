#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/parity/keys/other_jwks.h"
#include "tools/parity/new/tests/newkit.h"
#include "tools/parity/new/tests/seedlog.h"

enum {
    KIT_FILES = 8,
    KIT_DATA = PARITY_NEW_KIT_DATA,
    KIT_STORE = KIT_DATA + 65536,
    KIT_OLD_FILES = 2,
    KIT_OLD_DATA = 262144,
    KIT_OLD_STORE = KIT_OLD_DATA + 65536,
    KIT_TRANSCRIPT = 4194304,
    KIT_WHY = 1024
};

typedef struct kit_search {
    uint16_t system;
    uint16_t kind;
    newkit_record *records;
    size_t capacity;
    size_t count;
} kit_search;

static parity_new_runner runner;
static case_file file;
static simfs_t sim;
static simfs_t old_sim;
static _Alignas(16) unsigned char store[KIT_STORE];
static _Alignas(16) unsigned char old_store[KIT_OLD_STORE];
static char transcript_room[KIT_TRANSCRIPT];
static core_buf_t transcript;
static char line_room[NEWKIT_LINE_BYTES];
static char why_room[KIT_WHY];
static const char empty_keys[] = "{\"keys\":[]}";
static const char old_log_name[] = "club.dlog";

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

parity_new_runner *newkit_runner(void) {
    return &runner;
}

bool newkit_fresh_files(void) {
    size_t disk = parity_new_disk_bytes();
    size_t need = disk == 0 ? 0 : simfs_storage_bytes(KIT_FILES, disk);
    return need != 0 && need <= sizeof store && simfs_init(&sim, store, need, KIT_FILES, disk);
}

ports_kfs_t newkit_files(void) {
    return simfs_port(&sim);
}

void newkit_prepare(void) {
    parity_new_prepare(&runner, simfs_port(&sim), (parity_new_bodies){NULL, read_body});
}

parity_new_rc newkit_run_again(const char *text) {
    core_buf_t why;
    newkit_prepare();
    if (!core_buf_init(&why, why_room, sizeof why_room) || !core_buf_init(&transcript, transcript_room, sizeof transcript_room) ||
        case_read(&file, core_str_from_cstr(text), &why) != CASE_OK) {
        return PARITY_NEW_E_ARG;
    }
    return parity_new_run(&runner, &file, &transcript);
}

parity_new_rc newkit_run(const char *text) {
    if (!newkit_fresh_files()) {
        return PARITY_NEW_E_ARG;
    }
    return newkit_run_again(text);
}

const char *newkit_transcript(void) {
    return core_buf_cstr(&transcript);
}

const char *newkit_line(uint32_t step) {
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

bool newkit_line_starts(uint32_t step, const char *start) {
    return strncmp(newkit_line(step), start, strlen(start)) == 0;
}

bool newkit_line_holds(uint32_t step, const char *needle) {
    return strstr(newkit_line(step), needle) != NULL;
}

size_t newkit_file_bytes(void) {
    ports_kfs_t files = simfs_port(&sim);
    size_t length = 0;
    if (files.ops->read_all(files.ctx, parity_new_file_name(), NULL, 0, &length) == PORTS_KFS_E_NOT_FOUND) {
        return 0;
    }
    return length;
}

static bool keep_record(void *context, const rawfile_record *record) {
    kit_search *search = context;
    clock_tick tick = {.missed = 0, .reserved = 0};
    bool event = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    if (!event || record->system != search->system || record->head.kind != search->kind || search->count >= search->capacity) {
        return true;
    }
    if (record->payload != NULL && record->head.len >= sizeof tick) {
        memcpy(&tick, record->payload, sizeof tick);
    }
    search->records[search->count++] = (newkit_record){record->system, record->head.kind, tick.missed, record->head.time_us};
    return true;
}

size_t newkit_records(uint16_t system, uint16_t kind, newkit_record *records, size_t capacity) {
    kit_search search = {system, kind, records, capacity, 0};
    if (hostsim_records(&runner.sim, keep_record, &search) != RAWFILE_OK) {
        return 0;
    }
    return search.count;
}

core_str_t newkit_old_name(void) {
    return (core_str_t){old_log_name, sizeof old_log_name - 1u};
}

ports_kfs_t newkit_old_files(void) {
    ports_kfs_t files;
    size_t need = simfs_storage_bytes(KIT_OLD_FILES, KIT_OLD_DATA);
    if (need == 0 || need > sizeof old_store || !simfs_init(&old_sim, old_store, need, KIT_OLD_FILES, KIT_OLD_DATA)) {
        return (ports_kfs_t){NULL, NULL};
    }
    files = simfs_port(&old_sim);
    if (files.ops->replace(files.ctx, newkit_old_name(), seedlog_bytes().ptr, seedlog_bytes().len, 0600) != PORTS_KFS_OK) {
        return (ports_kfs_t){NULL, NULL};
    }
    return files;
}
