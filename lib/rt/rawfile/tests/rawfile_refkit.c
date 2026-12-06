#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_refkit.h"

enum { ORIGIN_CAP = 1024 };

static _Alignas(8) unsigned char g_origin[ORIGIN_CAP];
static _Alignas(8) unsigned char g_cursor_window[RAWFILE_MIN_WINDOW_BYTES];
static _Alignas(8) unsigned char g_window[REFKIT_WINDOW_BYTES];
static unsigned char g_body[REFKIT_OPEN_BODY_BYTES];

static bool read_origin(uint64_t origin_at, rawfile_record *origin) {
    uint32_t size;
    if (!fixture_read(origin_at, g_origin, RAWFILE_FRAME_BYTES)) return false;
    size = (uint32_t)g_origin[4] | ((uint32_t)g_origin[5] << 8) | ((uint32_t)g_origin[6] << 16) | ((uint32_t)g_origin[7] << 24);
    if (size > ORIGIN_CAP || !fixture_read(origin_at, g_origin, size)) return false;
    return rawfile_parse(g_origin, size, origin_at, origin) && origin->type == RAWFILE_EVENT;
}

uint32_t refkit_put_copy(unsigned char *where, uint32_t cap, uint64_t origin_at, uint64_t seq) {
    rawfile_record origin;
    rawfile_origin named;
    rawfile_event event;
    uint32_t size;
    if (!read_origin(origin_at, &origin)) return 0;
    named = (rawfile_origin){.system = origin.system, .seq = origin.head.seq, .offset = origin_at, .crc = 0};
    memset(&event, 0, sizeof event);
    event.system = REFKIT_RECEIVER;
    event.origin = &named;
    event.head = origin.head;
    event.head.seq = seq;
    event.head.cause = 0;
    size = rawfile_put_event(where, cap, &event);
    if (size == 0) return 0;
    memcpy(where + RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES, origin.payload, origin.head.len);
    return rawfile_seal(where, size) ? size : 0;
}

static uint32_t put_group(uint32_t group, unsigned char *area, uint32_t cap) {
    ev_bytes body = {g_body, sizeof g_body, 0};
    uint32_t used;
    if (group == 2) return refkit_put_copy(area, cap, REFKIT_FIRST_AT, 1);
    if (group == 3) return fixture_put_events(area, cap, 3, 1);
    memset(g_body, 0x5A, sizeof g_body);
    used = fixture_put_events(area, cap, 1, 2);
    if (used == 0) return 0;
    return used + rawfile_put_body(area + used, cap - used, RAWFILE_OPEN, body);
}

rawfile_rc refkit_commit_group(rawfile *file, uint32_t group) {
    uint32_t used = put_group(group, fixture_group_area(), FIXTURE_BUFFER_BYTES - RAWFILE_COMMIT_BYTES);
    if (used == 0) return RAWFILE_ARG;
    return rawfile_commit(file, fixture_group_area(), used, FIXTURE_BUFFER_BYTES);
}

bool refkit_build_with(rawfile *file, uint32_t groups, ports_kfs_t files) {
    static rawfile_guard guard;
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    uint32_t group;
    guard.poisoned = false;
    args.files = files;
    if (rawfile_open(file, &args, &opened) != RAWFILE_OK) return false;
    for (group = 1; group <= groups; group++) {
        if (refkit_commit_group(file, group) != RAWFILE_OK) return false;
    }
    return true;
}

bool refkit_build(rawfile *file, uint32_t groups) {
    return fixture_start() && refkit_build_with(file, groups, fixture_port());
}

bool refkit_received(const rawfile *file, rawfile_record *record) {
    rawfile_cursor cursor;
    if (!rawfile_cursor_init(&cursor, g_cursor_window, sizeof g_cursor_window, REFKIT_GROUP_TWO)) return false;
    if (rawfile_next(file, &cursor, record) != RAWFILE_OK) return false;
    return record->type == RAWFILE_RECEIVED && record->group == REFKIT_GROUP_TWO;
}

uint32_t refkit_crc_at(uint64_t offset) {
    unsigned char crc[4];
    if (!fixture_read(offset, crc, sizeof crc)) return 0;
    return (uint32_t)crc[0] | ((uint32_t)crc[1] << 8) | ((uint32_t)crc[2] << 16) | ((uint32_t)crc[3] << 24);
}

rawfile_record refkit_reference(const rawfile_record *copy) {
    rawfile_record reference = *copy;
    reference.payload = NULL;
    reference.origin.crc = refkit_crc_at(copy->origin.offset);
    return reference;
}

unsigned char *refkit_window(void) {
    return g_window;
}

bool refkit_truncate(uint64_t size) {
    ports_kfs_t port = fixture_port();
    return port.ops->truncate(port.ctx, fixture_name(), size) == PORTS_KFS_OK;
}
