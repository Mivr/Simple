#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/new/tests/seedlog.h"

enum {
    SHAPED_MAX = 40,
    KINDS = 6,
    PEOPLE = 4,
    FILES = 4,
    DATA = 131072,
    STORE = DATA + 65536,
    LOG_ROOM = 65536,
    OLD_HEADER = 32,
    OLD_RECORD = 104,
    OLD_EVENT = 96,
    OLD_KEPT_AT = 16,
    LISTED = 0x0B40
};

typedef struct span {
    const unsigned char *bytes;
    size_t len;
} span;

typedef struct walk {
    span old_log;
    span new_log;
    size_t old_at;
    size_t new_at;
    uint64_t old_seq;
    uint64_t new_seq;
    uint32_t dropped;
} walk;

static parity_new_runner runner;
static simfs_t old_sim;
static simfs_t new_sim;
static _Alignas(16) unsigned char old_store[STORE];
static _Alignas(16) unsigned char new_store[STORE];
static unsigned char old_room[LOG_ROOM];
static unsigned char new_room[LOG_ROOM];
static const char old_name[] = "club.dlog";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = count; index > 0; index--) {
        value = (value << 8u) | bytes[index - 1u];
    }
    return value;
}

static bool sealed(const unsigned char *record, uint64_t seq) {
    return load(record + OLD_EVENT, 4) == rawfile_crc32c(record, OLD_EVENT) && load(record + 8, 8) == seq &&
           load(record + OLD_EVENT + 4, 4) == (uint32_t)seq;
}

static void shaped_record(uint8_t choice) {
    uint32_t person = 1u + (uint32_t)(choice >> 4) % PEOPLE;
    switch (choice % KINDS) {
    case 0:
        seedlog_notify();
        break;
    case 1:
        seedlog_text(OLD_PEOPLE_ADDED, person, "Fuzz Person");
        break;
    case 2:
        seedlog_text_in(OLD_PEOPLE_EMAIL_SET, choice >> 4, person, "fuzz@example.org");
        break;
    case 3:
        (void)seedlog_called(person, 1755000000);
        break;
    case 4:
        seedlog_damage(choice >> 4);
        break;
    default:
        seedlog_record(SEEDLOG_NOTIFY_NEXT, 0, &choice, 1);
    }
}

static core_str_t old_bytes(const uint8_t *data, size_t size) {
    size_t count = size < SHAPED_MAX ? size : SHAPED_MAX;
    if (size > 0 && (data[0] & 1u) != 0) {
        return (core_str_t){(const char *)data + 1, size - 1u < LOG_ROOM ? size - 1u : LOG_ROOM};
    }
    seedlog_start();
    for (size_t index = 1; index < count; index++) {
        shaped_record(data[index]);
    }
    return seedlog_bytes();
}

static span stored(simfs_t *files, core_str_t name, unsigned char *room) {
    ports_kfs_t port = simfs_port(files);
    size_t length = 0;
    require(port.ops->read_all(port.ctx, name, room, LOG_ROOM, &length) == PORTS_KFS_OK);
    return (span){room, length};
}

static void check_kept(walk *state) {
    const unsigned char *before = state->old_log.bytes + state->old_at;
    const unsigned char *after = state->new_log.bytes + state->new_at;
    require(state->new_at + OLD_RECORD <= state->new_log.len);
    require(memcmp(before, after, 4) == 0 && memcmp(before + OLD_KEPT_AT, after + OLD_KEPT_AT, OLD_EVENT - OLD_KEPT_AT) == 0);
    require(sealed(after, state->new_seq));
    if (load(before + 4, 4) == (uint32_t)state->old_seq && load(before + 4, 4) != 0) {
        require(load(after + 4, 4) == (uint32_t)state->new_seq);
    }
    state->new_at += OLD_RECORD;
    state->new_seq++;
}

static bool step(walk *state) {
    const unsigned char *record = state->old_log.bytes + state->old_at;
    if (state->old_at + OLD_RECORD > state->old_log.len || !sealed(record, state->old_seq)) {
        return false;
    }
    if (load(record, 2) == LISTED) {
        state->dropped++;
    } else {
        check_kept(state);
    }
    state->old_at += OLD_RECORD;
    state->old_seq++;
    return true;
}

static void check_copy(span old_log, span new_log) {
    walk state = {old_log, new_log, OLD_HEADER, OLD_HEADER, 0, 0, 0};
    size_t rest;
    require(memcmp(old_log.bytes, new_log.bytes, OLD_HEADER) == 0);
    state.old_seq = load(old_log.bytes + 16, 8);
    state.new_seq = state.old_seq;
    while (step(&state)) {
    }
    rest = old_log.len - state.old_at;
    require(state.dropped == runner.seeder.filter.dropped);
    require(new_log.len == state.new_at + rest);
    require(memcmp(old_log.bytes + state.old_at, new_log.bytes + state.new_at, rest) == 0);
}

static void prepare_files(core_str_t log) {
    ports_kfs_t port;
    size_t need = simfs_storage_bytes(FILES, DATA);
    require(need != 0 && need <= sizeof old_store);
    require(simfs_init(&old_sim, old_store, need, FILES, DATA) && simfs_init(&new_sim, new_store, need, FILES, DATA));
    port = simfs_port(&old_sim);
    require(port.ops->replace(port.ctx, core_str_from_cstr(old_name), log.ptr, log.len, 0600) == PORTS_KFS_OK);
    parity_new_prepare(&runner, simfs_port(&new_sim), (parity_new_bodies){NULL, NULL});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t log = old_bytes(data, size);
    span old_log;
    span new_log;
    prepare_files(log);
    require(parity_new_drop_listed(&runner, simfs_port(&old_sim), core_str_from_cstr(old_name)));
    old_log = stored(&old_sim, core_str_from_cstr(old_name), old_room);
    new_log = stored(&new_sim, parity_new_seed_name(), new_room);
    require(old_log.len == log.len && memcmp(old_log.bytes, log.ptr, log.len) == 0);
    if (old_log.len < OLD_HEADER) {
        require(new_log.len == old_log.len && memcmp(old_log.bytes, new_log.bytes, old_log.len) == 0);
        return 0;
    }
    check_copy(old_log, new_log);
    return 0;
}
