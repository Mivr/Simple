#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum { STORE_BYTES = FIXTURE_DATA_CAP + 65536, RAW_BYTES = FIXTURE_DATA_CAP / 2 };

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static _Alignas(8) unsigned char g_buffer[FIXTURE_BUFFER_BYTES];
static _Alignas(8) unsigned char g_group[FIXTURE_BUFFER_BYTES];
static unsigned char g_raw[RAW_BYTES];
static simfs_t g_fs;
static simrng_t g_rng;

bool fixture_start(void) {
    if (simfs_storage_bytes(FIXTURE_FILES, FIXTURE_DATA_CAP) > STORE_BYTES) return false;
    simrng_seed(&g_rng, FIXTURE_SEED);
    return simfs_init(&g_fs, g_store, sizeof g_store, FIXTURE_FILES, FIXTURE_DATA_CAP);
}

simfs_t *fixture_fs(void) {
    return &g_fs;
}

ports_kfs_t fixture_port(void) {
    return simfs_port(&g_fs);
}

core_str_t fixture_name(void) {
    return core_str_from_cstr("events");
}

unsigned char *fixture_buffer(void) {
    return g_buffer;
}

unsigned char *fixture_group_area(void) {
    return g_group;
}

bool fixture_fault(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {kind, arg};
    return simfs_fault(&g_fs, &fault);
}

rawfile_open_args fixture_args(rawfile_guard *guard, fixture_visits *visits) {
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = fixture_port();
    args.random = simrng_port(&g_rng);
    args.name = fixture_name();
    args.guard = guard;
    args.group_max = FIXTURE_GROUP_MAX;
    args.buffer = g_buffer;
    args.buffer_bytes = sizeof g_buffer;
    args.visit = fixture_visit_record;
    args.context = visits;
    return args;
}

rawfile_rc fixture_open(rawfile *file, rawfile_guard *guard, fixture_visits *visits, rawfile_opened *opened) {
    rawfile_open_args args = fixture_args(guard, visits);
    return fixture_open_with(file, &args, visits, opened);
}

rawfile_rc fixture_open_with(rawfile *file, const rawfile_open_args *args, fixture_visits *visits, rawfile_opened *opened) {
    if (visits != NULL) visits->count = 0;
    return rawfile_open(file, args, opened);
}

bool fixture_visit_record(void *context, const rawfile_record *record) {
    fixture_visits *visits = context;
    fixture_visit *visit;
    if (visits == NULL) return true;
    if (visits->count < FIXTURE_MAX_VISITS) {
        visit = &visits->visits[visits->count];
        visit->offset = record->offset;
        visit->group = record->group;
        visit->seq = record->head.seq;
        visit->size = record->size;
        visit->type = record->type;
    }
    visits->count++;
    return visits->refuse_at == 0 || visits->count < visits->refuse_at;
}

static void fill_payload(unsigned char *payload, uint64_t seq, uint32_t len) {
    uint32_t index;
    for (index = 0; index < len; index++) payload[index] = (unsigned char)((seq * 7u + index) & 0xFFu);
}

uint32_t fixture_put_sized(unsigned char *where, uint32_t cap, uint64_t seq, uint32_t len) {
    rawfile_event event;
    uint32_t size;
    memset(&event, 0, sizeof event);
    event.system = FIXTURE_SYSTEM;
    event.head.len = len;
    event.head.kind = FIXTURE_KIND;
    event.head.seq = seq;
    event.head.time_us = (int64_t)(seq * 1000u);
    size = rawfile_put_event(where, cap, &event);
    if (size == 0) return 0;
    fill_payload(where + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, seq, len);
    return rawfile_seal(where, size) ? size : 0;
}

uint32_t fixture_put_events(unsigned char *where, uint32_t cap, uint64_t first_seq, uint32_t count) {
    uint32_t used = 0;
    uint32_t index;
    uint32_t size;
    for (index = 0; index < count; index++) {
        size = fixture_put_sized(where + used, cap - used, first_seq + index, FIXTURE_LEN);
        if (size == 0) return 0;
        used += size;
    }
    return used;
}

rawfile_rc fixture_commit(rawfile *file, uint64_t first_seq, uint32_t count) {
    uint32_t used = fixture_put_events(g_group, sizeof g_group, first_seq, count);
    if (used == 0 && count > 0) return RAWFILE_ARG;
    return rawfile_commit(file, g_group, used, sizeof g_group);
}

bool fixture_make_file(rawfile *file, uint32_t groups, uint32_t per_group) {
    static rawfile_guard guard;
    rawfile_opened opened;
    uint32_t index;
    guard.poisoned = false;
    if (fixture_open(file, &guard, NULL, &opened) != RAWFILE_OK) return false;
    for (index = 0; index < groups; index++) {
        if (fixture_commit(file, 1u + (uint64_t)index * per_group, per_group) != RAWFILE_OK) return false;
    }
    return true;
}

uint64_t fixture_size(void) {
    ports_kfs_t port = fixture_port();
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, fixture_name(), NULL, 0, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG ? size : UINT64_MAX;
}

bool fixture_read(uint64_t offset, unsigned char *into, uint32_t count) {
    ports_kfs_t port = fixture_port();
    size_t got = 0;
    return port.ops->read_at(port.ctx, fixture_name(), offset, into, count, &got) == PORTS_KFS_OK && got == count;
}

bool fixture_append_raw(const unsigned char *bytes, uint32_t count) {
    ports_kfs_t port = fixture_port();
    return port.ops->append_sync(port.ctx, fixture_name(), bytes, count) == PORTS_KFS_OK;
}

bool fixture_replace_raw(const unsigned char *bytes, uint32_t count) {
    ports_kfs_t port = fixture_port();
    return port.ops->replace(port.ctx, fixture_name(), bytes, count, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

bool fixture_exists(core_str_t name) {
    ports_kfs_t port = fixture_port();
    size_t size = 0;
    ports_kfs_err_t err = port.ops->read_all(port.ctx, name, NULL, 0, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG;
}

bool fixture_flip(uint64_t offset) {
    uint64_t size = fixture_size();
    if (size > RAW_BYTES || offset >= size || !fixture_read(0, g_raw, (uint32_t)size)) return false;
    g_raw[offset] ^= 0x01u;
    return fixture_replace_raw(g_raw, (uint32_t)size);
}

bool fixture_write_at(uint64_t offset, const unsigned char *bytes, uint32_t count) {
    uint64_t size = fixture_size();
    if (size > RAW_BYTES || offset + count > size || !fixture_read(0, g_raw, (uint32_t)size)) return false;
    memcpy(g_raw + offset, bytes, count);
    return fixture_replace_raw(g_raw, (uint32_t)size);
}

static ports_kfs_t tear_inner(void *ctx) {
    return ((tear_state *)ctx)->inner;
}

static bool tear_refuses(const tear_state *tear, core_str_t name) {
    if (tear->refusal == PORTS_KFS_OK || name.len != tear->refused.len) return false;
    return memcmp(name.ptr, tear->refused.ptr, name.len) == 0;
}

static ports_kfs_err_t tear_read_all(void *ctx, core_str_t name, void *buf, size_t cap, size_t *bytes) {
    ports_kfs_t inner = tear_inner(ctx);
    if (tear_refuses(ctx, name)) return ((tear_state *)ctx)->refusal;
    return inner.ops->read_all(inner.ctx, name, buf, cap, bytes);
}

static ports_kfs_err_t tear_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *bytes) {
    ports_kfs_t inner = tear_inner(ctx);
    return inner.ops->read_at(inner.ctx, name, offset, buf, cap, bytes);
}

static ports_kfs_err_t tear_truncate(void *ctx, core_str_t name, uint64_t size) {
    ports_kfs_t inner = tear_inner(ctx);
    return inner.ops->truncate(inner.ctx, name, size);
}

static ports_kfs_err_t tear_replace(void *ctx, core_str_t name, const void *bytes, size_t count, uint16_t mode) {
    ports_kfs_t inner = tear_inner(ctx);
    return inner.ops->replace(inner.ctx, name, bytes, count, mode);
}

static ports_kfs_err_t tear_append_sync(void *ctx, core_str_t name, const void *bytes, size_t count) {
    tear_state *tear = ctx;
    tear->appends++;
    if (tear->appends == tear->arm_before) {
        if (!simfs_fault(tear->simulated, &tear->first)) return PORTS_KFS_E_ARG;
        if (tear->second.kind != SIMFS_FAULT_NONE && !simfs_fault(tear->simulated, &tear->second)) return PORTS_KFS_E_ARG;
    }
    return tear->inner.ops->append_sync(tear->inner.ctx, name, bytes, count);
}

static ports_kfs_err_t tear_list(void *ctx, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *count,
                                 bool *more) {
    ports_kfs_t inner = tear_inner(ctx);
    return inner.ops->list(inner.ctx, after, out, cap, count, more);
}

static ports_kfs_err_t tear_remove(void *ctx, core_str_t name) {
    ports_kfs_t inner = tear_inner(ctx);
    return inner.ops->remove(inner.ctx, name);
}

static ports_kfs_err_t tear_free_bytes(void *ctx, uint64_t *out) {
    ports_kfs_t inner = tear_inner(ctx);
    return inner.ops->free_bytes(inner.ctx, out);
}

static const ports_kfs_ops_t tear_ops = {tear_read_all, tear_read_at,  tear_truncate,   tear_replace,
                                         tear_append_sync, tear_list, tear_remove, tear_free_bytes};

ports_kfs_t tear_port(tear_state *tear, uint32_t arm_before, simfs_fault_t first, simfs_fault_t second) {
    ports_kfs_t port = {&tear_ops, tear};
    tear->simulated = &g_fs;
    tear->inner = fixture_port();
    tear->appends = 0;
    tear->arm_before = arm_before;
    tear->first = first;
    tear->second = second;
    tear->refused = core_str_from_cstr("");
    tear->refusal = PORTS_KFS_OK;
    return port;
}
