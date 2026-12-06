#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    DATA_CAP = 1024 * 1024,
    STORE_BYTES = DATA_CAP + 65536,
    BUFFER_BYTES = RAWFILE_MAX_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    GROUP_BYTES = 64 * 1024,
    IMAGE_BYTES = DATA_CAP / 4,
    MAX_SEEN = 4096,
    MODES = 3
};

typedef struct seen_record {
    uint64_t offset;
    uint64_t group;
    uint64_t seq;
    uint32_t size;
    uint32_t type;
} seen_record;

typedef struct seen_list {
    seen_record records[MAX_SEEN];
    uint32_t count;
} seen_list;

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t where;
} fuzz_input;

static _Alignas(16) unsigned char g_store[STORE_BYTES];
static _Alignas(8) unsigned char g_buffer[BUFFER_BYTES];
static _Alignas(8) unsigned char g_window[RAWFILE_MIN_WINDOW_BYTES];
static _Alignas(8) unsigned char g_group[GROUP_BYTES + RAWFILE_COMMIT_BYTES];
static unsigned char g_image[IMAGE_BYTES];
static unsigned char g_after[IMAGE_BYTES];
static simfs_t g_fs;
static simrng_t g_rng;
static rawfile g_file;
static seen_list g_first;
static seen_list g_second;
static seen_list g_read;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(fuzz_input *input) {
    if (input->where >= input->size) return 0;
    return input->data[input->where++];
}

static core_str_t file_name(void) {
    return core_str_from_cstr("fuzz");
}

static core_str_t side_name(void) {
    return core_str_from_cstr("fuzz.cut");
}

static bool remember(void *context, const rawfile_record *record) {
    seen_list *seen = context;
    seen_record *slot;
    if (seen->count < MAX_SEEN) {
        slot = &seen->records[seen->count];
        slot->offset = record->offset;
        slot->group = record->group;
        slot->seq = record->head.seq;
        slot->size = record->size;
        slot->type = (uint32_t)record->type;
    }
    seen->count++;
    return true;
}

static rawfile_rc open_file(bool read_only, seen_list *seen, rawfile_opened *opened) {
    static rawfile_guard guard;
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    guard.poisoned = false;
    seen->count = 0;
    args.files = simfs_port(&g_fs);
    args.random = simrng_port(&g_rng);
    args.name = file_name();
    args.guard = &guard;
    args.group_max = RAWFILE_MIN_GROUP_BYTES;
    args.read_only = read_only;
    args.buffer = g_buffer;
    args.buffer_bytes = sizeof g_buffer;
    args.visit = remember;
    args.context = seen;
    return rawfile_open(&g_file, &args, opened);
}

static uint32_t put_record(fuzz_input *input, unsigned char *where, uint32_t cap, uint64_t seq) {
    rawfile_event event;
    uint32_t len = (uint32_t)take(input) * 3u;
    uint32_t made;
    uint32_t index;
    memset(&event, 0, sizeof event);
    event.system = 1;
    event.head.len = len;
    event.head.seq = seq;
    made = rawfile_put_event(where, cap, &event);
    if (made == 0) return 0;
    for (index = 0; index < len; index++) where[RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + index] = take(input);
    return rawfile_seal(where, made) ? made : 0;
}

static uint32_t put_group(fuzz_input *input, uint64_t *seq) {
    uint32_t records = 1u + take(input) % 4u;
    uint32_t used = 0;
    uint32_t index;
    uint32_t made;
    for (index = 0; index < records; index++) {
        made = put_record(input, g_group + used, GROUP_BYTES - used, (*seq)++);
        if (made == 0) break;
        used += made;
    }
    return used;
}

static bool write_groups(fuzz_input *input) {
    rawfile_opened opened;
    uint32_t groups = take(input) % 5u;
    uint32_t index;
    uint64_t seq = 1;
    simrng_seed(&g_rng, take(input));
    if (open_file(false, &g_first, &opened) != RAWFILE_OK) return false;
    for (index = 0; index < groups; index++) {
        if (rawfile_commit(&g_file, g_group, put_group(input, &seq), sizeof g_group) != RAWFILE_OK) return false;
    }
    if ((take(input) & 1u) == 0) return true;
    return rawfile_commit(&g_file, g_group, put_group(input, &seq), sizeof g_group) == RAWFILE_OK;
}

static bool file_bytes(unsigned char *into, size_t *size) {
    ports_kfs_t port = simfs_port(&g_fs);
    return port.ops->read_all(port.ctx, file_name(), into, IMAGE_BYTES, size) == PORTS_KFS_OK;
}

static bool replace_file(const unsigned char *bytes, size_t size) {
    ports_kfs_t port = simfs_port(&g_fs);
    return port.ops->replace(port.ctx, file_name(), bytes, size, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static void store32(unsigned char *where, uint32_t value) {
    uint32_t index;
    for (index = 0; index < 4; index++) where[index] = (unsigned char)((value >> (8 * index)) & 0xFFu);
}

static uint32_t put_forged_commit(fuzz_input *input, uint32_t used) {
    ports_kfs_t port = simfs_port(&g_fs);
    unsigned char *commit = g_group + used;
    size_t got = 0;
    memset(commit, 0, RAWFILE_COMMIT_BYTES);
    store32(commit + 4, RAWFILE_COMMIT_BYTES);
    commit[10] = RAWFILE_COMMIT;
    store32(commit + 16, (take(input) & 1u) != 0 ? used : take(input));
    store32(commit + 20, take(input) % 6u);
    commit[24] = take(input) % 8u;
    if (port.ops->read_at(port.ctx, file_name(), 24, commit + 32, 8, &got) != PORTS_KFS_OK || got != 8) return 0;
    if ((take(input) & 1u) != 0) commit[32 + take(input) % 8u] ^= 1u;
    return rawfile_seal(commit, RAWFILE_COMMIT_BYTES) ? RAWFILE_COMMIT_BYTES : 0;
}

static bool append_tail(fuzz_input *input) {
    ports_kfs_t port = simfs_port(&g_fs);
    uint32_t used;
    uint64_t seq = 1000;
    if (!write_groups(input)) return false;
    used = put_group(input, &seq);
    if ((take(input) & 1u) != 0) used += put_forged_commit(input, used);
    used -= used > 0 ? take(input) % used : 0;
    if (port.ops->append_sync(port.ctx, file_name(), g_group, used) != PORTS_KFS_OK) return false;
    used = (uint32_t)(input->size - input->where);
    return port.ops->append_sync(port.ctx, file_name(), input->data + input->where, used) == PORTS_KFS_OK;
}

static bool damage_groups(fuzz_input *input) {
    size_t size = 0;
    uint32_t flips;
    uint32_t index;
    if (!write_groups(input) || !file_bytes(g_image, &size) || size == 0) return false;
    flips = take(input) % 4u;
    for (index = 0; index < flips; index++) {
        size_t where = (((size_t)take(input) << 8) | take(input)) % size;
        g_image[where] ^= (unsigned char)(1u + take(input));
    }
    if ((take(input) & 1u) != 0) size -= (((size_t)take(input) << 8) | take(input)) % size;
    return replace_file(g_image, size);
}

static bool make_file(fuzz_input *input) {
    uint8_t mode = take(input) % MODES;
    if (mode == 1) return append_tail(input);
    if (mode == 2) return damage_groups(input);
    return replace_file(input->data + input->where, input->size - input->where);
}

static bool same_seen(const seen_list *first, const seen_list *second) {
    uint32_t count = first->count < MAX_SEEN ? first->count : MAX_SEEN;
    return first->count == second->count && memcmp(first->records, second->records, count * sizeof first->records[0]) == 0;
}

static void require_cursor_reads(const seen_list *seen) {
    rawfile_cursor cursor;
    rawfile_record record;
    rawfile_rc result;
    g_read.count = 0;
    require(rawfile_cursor_init(&cursor, g_window, sizeof g_window, RAWFILE_HEADER_BYTES));
    while ((result = rawfile_next(&g_file, &cursor, &record)) == RAWFILE_OK) require(remember(&g_read, &record));
    require(result == RAWFILE_END && same_seen(seen, &g_read));
}

static void require_unchanged(size_t before) {
    size_t after = 0;
    require(file_bytes(g_after, &after) && after == before && memcmp(g_image, g_after, before) == 0);
}

static bool side_present(void) {
    ports_kfs_t port = simfs_port(&g_fs);
    size_t size = 0;
    return port.ops->read_all(port.ctx, side_name(), NULL, 0, &size) != PORTS_KFS_E_NOT_FOUND;
}

static void check_opens(void) {
    rawfile_opened looked;
    rawfile_opened opened;
    size_t before = 0;
    rawfile_rc result;
    require(file_bytes(g_image, &before));
    result = open_file(true, &g_first, &looked);
    require(result == RAWFILE_OK || result == RAWFILE_CORRUPT);
    require_unchanged(before);
    require(side_snapshot(simfs_port(&g_fs), file_name()));
    require(open_file(false, &g_second, &opened) == result && same_seen(&g_first, &g_second));
    require(side_keeps_every_byte(simfs_port(&g_fs), file_name(), side_name()));
    if (result != RAWFILE_OK) {
        require_unchanged(before);
        require(!side_present());
        return;
    }
    require(opened.saved == (opened.torn_bytes > 0) && opened.saved_at == 0 && side_present() == opened.saved);
    require(opened.torn_bytes == looked.torn_bytes && opened.end == looked.end && opened.end + opened.torn_bytes == before);
    require_cursor_reads(&g_second);
    require(open_file(false, &g_first, &looked) == RAWFILE_OK && looked.torn_bytes == 0 && looked.end == opened.end);
    require(same_seen(&g_first, &g_second));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size, 0};
    require(simfs_init(&g_fs, g_store, sizeof g_store, 4, DATA_CAP));
    if (!make_file(&input)) return 0;
    check_opens();
    return 0;
}
