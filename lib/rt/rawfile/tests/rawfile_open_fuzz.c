#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_resolve_model.h"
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
    MODES = 3,
    EVENTS_MAX = 32,
    PAYLOAD_MAX = 768,
    SENDER = 1,
    RECEIVER = 2,
    STRANGER = 3,
    POISON_BYTES = 16,
    POISON = 0xA5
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

typedef struct written_event {
    uint64_t offset;
    uint64_t seq;
    int64_t time_us;
    uint32_t len;
    unsigned char payload[PAYLOAD_MAX];
} written_event;

typedef struct written_list {
    written_event events[EVENTS_MAX];
    uint32_t count;
    uint64_t base;
} written_list;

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
static _Alignas(8) unsigned char g_origin_window[RAWFILE_ORIGIN_WINDOW_BYTES + POISON_BYTES];
static size_t g_image_size;
static written_list g_written;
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

static bool all_poison(const unsigned char *bytes) {
    uint32_t index;
    for (index = 0; index < POISON_BYTES; index++) {
        if (bytes[index] != POISON) return false;
    }
    return true;
}

static void require_resolve(rawfile_record *record) {
    model_image image = {g_image, g_image_size, rawfile_synced_end(&g_file)};
    rawfile_rc expected = model_resolve(&image, record);
    uint32_t want = model_origin_bytes(record);
    rawfile_record before;
    rawfile_rc result;
    memcpy(&before, record, sizeof before);
    memset(g_origin_window, POISON, (size_t)want + POISON_BYTES);
    result = rawfile_resolve(&g_file, record, g_origin_window, RAWFILE_ORIGIN_WINDOW_BYTES);
    require(result == expected);
    if (result == RAWFILE_OK) {
        require(record->payload == g_origin_window + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES);
        require(all_poison(g_origin_window + want));
        before.payload = record->payload;
    }
    require(memcmp(&before, record, sizeof before) == 0);
}

static uint32_t crc_in_image(uint64_t offset) {
    const unsigned char *bytes = g_image + offset;
    if (g_image_size < 4 || offset > g_image_size - 4) return 0;
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static rawfile_record self_reference(const rawfile_record *record) {
    rawfile_record reference;
    memset(&reference, 0, sizeof reference);
    reference.type = RAWFILE_RECEIVED;
    reference.system = RECEIVER;
    reference.origin.system = record->system;
    reference.origin.seq = record->head.seq;
    reference.origin.offset = record->offset;
    reference.origin.crc = record->crc;
    reference.head = record->head;
    if (record->type != RAWFILE_EVENT && record->size >= RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES) {
        reference.head.len = record->size - (RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES);
    }
    reference.group = UINT64_MAX;
    return reference;
}

static void probe_written(const rawfile_record *record) {
    const written_event *source;
    rawfile_record reference;
    if (g_written.count == 0) return;
    source = &g_written.events[(record->offset / 8u) % g_written.count];
    memset(&reference, 0, sizeof reference);
    reference.type = RAWFILE_RECEIVED;
    reference.origin.system = SENDER;
    reference.origin.seq = source->seq;
    reference.origin.offset = source->offset;
    reference.origin.crc = crc_in_image(source->offset);
    reference.head.len = source->len;
    reference.head.time_us = source->time_us;
    reference.group = UINT64_MAX;
    require_resolve(&reference);
    reference.payload = source->payload;
    reference.group = record->group;
    require_resolve(&reference);
}

static void check_received(const rawfile_record *record) {
    rawfile_record variant = *record;
    require_resolve(&variant);
    variant = *record;
    variant.group = UINT64_MAX;
    require_resolve(&variant);
    variant = *record;
    variant.group = model_origin_end(record);
    require_resolve(&variant);
    variant = *record;
    variant.payload = NULL;
    variant.origin.crc = crc_in_image(record->origin.offset);
    require_resolve(&variant);
    variant.payload = NULL;
    variant.origin.crc ^= 1u;
    require_resolve(&variant);
}

static void check_resolves(const rawfile_record *record) {
    rawfile_record reference = self_reference(record);
    require_resolve(&reference);
    probe_written(record);
    if (record->type == RAWFILE_RECEIVED) check_received(record);
}

static bool remember(void *context, const rawfile_record *record) {
    seen_list *seen = context;
    seen_record *slot;
    check_resolves(record);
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

static uint64_t offset_of(const unsigned char *where) {
    return g_written.base + (uint64_t)(where - g_group);
}

static void remember_event(const unsigned char *where, const ev_head *head) {
    written_event *slot;
    if (g_written.count >= EVENTS_MAX || head->len > PAYLOAD_MAX) return;
    slot = &g_written.events[g_written.count];
    slot->offset = offset_of(where);
    slot->seq = head->seq;
    slot->time_us = head->time_us;
    slot->len = head->len;
    memcpy(slot->payload, where + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, head->len);
    g_written.count++;
}

static uint32_t put_event(fuzz_input *input, unsigned char *where, uint32_t cap, uint64_t seq) {
    rawfile_event event;
    uint32_t len = (uint32_t)take(input) * 3u;
    uint32_t made;
    uint32_t index;
    memset(&event, 0, sizeof event);
    event.system = SENDER;
    event.head.len = len;
    event.head.seq = seq;
    event.head.time_us = (int64_t)take(input) - 128;
    made = rawfile_put_event(where, cap, &event);
    if (made == 0) return 0;
    for (index = 0; index < len; index++) where[RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + index] = take(input);
    if (!rawfile_seal(where, made)) return 0;
    remember_event(where, &event.head);
    return made;
}

static void perturb(fuzz_input *input, rawfile_origin *origin, ev_head *head) {
    uint8_t choice = take(input) % 16u;
    uint8_t amount = take(input);
    if (choice == 1) origin->seq++;
    if (choice == 2) origin->system = STRANGER;
    if (choice == 3) head->time_us++;
    if (choice == 4) head->len++;
    if (choice == 5 && head->len > 0) head->len--;
    if (choice == 6) origin->offset += 8u * amount;
    if (choice == 7) origin->offset -= 8u;
    if (choice == 8) origin->offset = 8u * amount;
}

static void copy_payload(fuzz_input *input, unsigned char *payload, const written_event *source, uint32_t len) {
    uint32_t index;
    uint8_t flip;
    uint8_t place;
    for (index = 0; index < len; index++) payload[index] = index < source->len ? source->payload[index] : take(input);
    flip = take(input);
    place = take(input);
    if (len > 0 && flip % 8u == 0) payload[place % len] ^= 1u;
}

static uint32_t put_received(fuzz_input *input, unsigned char *where, uint32_t cap, uint64_t seq) {
    const written_event *source;
    rawfile_origin origin;
    rawfile_event event;
    uint32_t made;
    uint8_t pick = take(input);
    if (g_written.count == 0) return put_event(input, where, cap, seq);
    source = &g_written.events[pick % g_written.count];
    origin = (rawfile_origin){.system = SENDER, .seq = source->seq, .offset = source->offset, .crc = 0};
    memset(&event, 0, sizeof event);
    event.system = RECEIVER;
    event.origin = &origin;
    event.head.len = source->len;
    event.head.seq = seq;
    event.head.time_us = source->time_us;
    perturb(input, &origin, &event.head);
    made = rawfile_put_event(where, cap, &event);
    if (made == 0) return 0;
    copy_payload(input, where + RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES, source, event.head.len);
    return rawfile_seal(where, made) ? made : 0;
}

static uint32_t put_open(fuzz_input *input, unsigned char *where, uint32_t cap) {
    unsigned char body[64];
    ev_bytes open_body = {body, take(input) % (uint32_t)sizeof body, 0};
    uint32_t index;
    for (index = 0; index < open_body.len; index++) body[index] = take(input);
    return rawfile_put_body(where, cap, RAWFILE_OPEN, open_body);
}

static uint32_t put_record(fuzz_input *input, unsigned char *where, uint32_t cap, uint64_t seq) {
    uint8_t choice = take(input) % 4u;
    if (choice == 2) return put_received(input, where, cap, seq);
    if (choice == 3) return put_open(input, where, cap);
    return put_event(input, where, cap, seq);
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
        g_written.base = rawfile_synced_end(&g_file);
        if (rawfile_commit(&g_file, g_group, put_group(input, &seq), sizeof g_group) != RAWFILE_OK) return false;
    }
    if ((take(input) & 1u) == 0) return true;
    g_written.base = rawfile_synced_end(&g_file);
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
    g_written.base = rawfile_synced_end(&g_file);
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
    g_image_size = before;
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
    g_written.count = 0;
    require(simfs_init(&g_fs, g_store, sizeof g_store, 4, DATA_CAP));
    if (!make_file(&input)) return 0;
    check_opens();
    return 0;
}
