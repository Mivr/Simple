#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/blobs/tests/fixture.h"

enum {
    OPERATIONS_MAX = 48,
    STREAMS_USED = 4,
    PART_MOST = 64,
    PUT_MOST = 256,
    OPERATION_KINDS = 11,
    KEPT = 8,
    RESTARTS_MOST = 1
};

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

static fx_record record;
static unsigned char body[PUT_MOST];
static unsigned char kept_hashes[KEPT][IO_HASH_BYTES];
static uint32_t kept_count;
static bool prepared;
static uint32_t restarts;
static uint64_t idle_shadow[BLOBS_STREAMS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint64_t next_wide(fuzz_bytes *bytes) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < 8; index++) value = value << 8 | next_byte(bytes);
    return value;
}

static bool blob_dir_alive(void) {
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    uint64_t free_bytes = 0;
    return files.ops->free_bytes(files.ctx, &free_bytes) == PORTS_KFS_OK;
}

static void check_window(const unsigned char *hash) {
    unsigned char digest[IO_HASH_BYTES];
    uint32_t bytes = 0;
    const unsigned char *window = blobs_window(&fx_store, hash, &bytes);
    if (window == NULL) {
        require(bytes == 0);
        return;
    }
    require(bytes <= BLOBS_BYTES_MAX);
    fx_hash(window, bytes, digest);
    require(memcmp(digest, hash, IO_HASH_BYTES) == 0);
}

static void check_directory(void) {
    fx_census census;
    require(fx_bad_names == 0);
    require(fx_bad_answers == 0);
    if (!blob_dir_alive()) return;
    census = fx_count_files();
    require(census.unsound == 0);
    for (uint32_t index = 0; index < fx_stored_count && index < FIXTURE_STORED_KEPT; index++) {
        uint32_t bytes = 0;
        require(blobs_window(&fx_store, fx_stored_hashes[index], &bytes) != NULL);
    }
}

static uint32_t answers_waiting(void) {
    uint32_t held = drv_inlet_holding(&fx_store.inlet) ? 1u : 0u;
    return fx_queued(INK) + fx_queued(PAD) + held + fx_store.pending_count;
}

static uint32_t streams_open(void) {
    uint32_t open = 0;
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) open += fx_store.streams[index].state != 0 ? 1u : 0u;
    return open;
}

static bool key_open(uint16_t system, uint64_t stream) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        const blobs_stream *slot = &fx_store.streams[index];
        if (slot->state != 0 && slot->system == system && slot->stream == stream) return true;
    }
    return false;
}

static bool opens_a_stream(void) {
    io_blob_part part;
    bool part_kind = record.kind == KIND_PART || (record.system == INK && record.kind == OTHER_PART);
    if (!part_kind || record.again || record.system > PAD || record.len < IO_BLOB_PART_BYTES) return false;
    memcpy(&part, record.bytes, sizeof part);
    return part.index == 0;
}

static void shadow_sync(void) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) idle_shadow[index] = fx_store.streams[index].idle_ms;
}

static bool slot_moved(const blobs_stream *before, const blobs_stream *after) {
    if (before->state == 0) return true;
    return before->system != after->system || before->stream != after->stream || before->parts != after->parts;
}

static void check_idle_after_delivery(const blobs_stream *before) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        const blobs_stream *slot = &fx_store.streams[index];
        if (slot->state == 0) continue;
        if (slot_moved(&before[index], slot)) idle_shadow[index] = 0;
        require(slot->idle_ms == idle_shadow[index]);
    }
}

static void check_idle_after_turn(uint32_t away, const blobs_stream *before) {
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) {
        bool due;
        if (before[index].state == 0) continue;
        idle_shadow[index] += away;
        due = idle_shadow[index] >= BLOBS_STREAM_IDLE_MS;
        require((fx_store.streams[index].state == 0) == due);
        require(due || fx_store.streams[index].idle_ms == idle_shadow[index]);
    }
}

static void deliver_counted(void) {
    blobs_stream slots[BLOBS_STREAMS];
    uint64_t stream;
    uint32_t before = answers_waiting();
    bool full = fx_store.pending_count == BLOBS_ANSWERS;
    bool open_before;
    bool open_after;
    memcpy(&stream, record.bytes + offsetof(io_blob_part, stream), sizeof stream);
    open_before = key_open(record.system, stream);
    memcpy(slots, fx_store.streams, sizeof slots);
    require(fx_deliver(&record));
    check_idle_after_delivery(slots);
    open_after = key_open(record.system, stream);
    if (full) return;
    if (open_before || opens_a_stream()) {
        require(answers_waiting() - before == (open_after ? 0u : 1u));
        return;
    }
    require(answers_waiting() == before && !open_after);
}

static void deliver_part(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    uint32_t len = 1u + next_byte(bytes) % PART_MOST;
    record.system = shape & 1u;
    fx_part_record(&record, (shape >> 1) % STREAMS_USED, (shape >> 3) % 6u, len);
    record.again = (shape & 0x80u) != 0;
    deliver_counted();
}

static void deliver_close(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    uint32_t parts = next_byte(bytes) % 7u;
    uint64_t total = (shape & 0x40u) != 0 ? next_wide(bytes) : (uint64_t)parts * (1u + next_byte(bytes) % PART_MOST);
    record.system = shape & 1u;
    fx_close_record(&record, (shape >> 1) % STREAMS_USED, parts, total);
    record.again = (shape & 0x80u) != 0;
    deliver_counted();
}

static void deliver_raw(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    uint32_t fixed = (shape & 1u) != 0 ? IO_BLOB_PART_BYTES : IO_BLOB_CLOSE_BYTES;
    memset(record.bytes, 0, IO_BLOB_CLOSE_BYTES + PART_MOST);
    for (uint32_t index = 0; index < fixed; index++) record.bytes[index] = next_byte(bytes);
    record.system = (shape >> 1) % 3u;
    record.kind = (uint16_t)((shape & 1u) != 0 ? KIND_PART : KIND_CLOSE);
    record.kind = (uint16_t)((shape & 0x20u) != 0 ? OTHER_PART + (shape & 1u) : record.kind);
    record.len = (uint32_t)next_byte(bytes) % (IO_BLOB_CLOSE_BYTES + PART_MOST);
    record.again = (shape & 0x80u) != 0;
    deliver_counted();
}

static void put_blob(fuzz_bytes *bytes) {
    static const uint16_t kinds[] = {KIND_STORED, OTHER_STORED, KIND_PART, OTHER_CLOSE};
    unsigned char hash[IO_HASH_BYTES];
    uint8_t shape = next_byte(bytes);
    blobs_put_request put = {.system = (uint16_t)(shape % 3u), .source = (uint8_t)((shape >> 2) % 4u), .bytes = body,
                             .stream = next_byte(bytes), .len = next_byte(bytes) % PUT_MOST};
    put.kind = kinds[(shape >> 4) % 4u];
    put.reserved[0] = (uint8_t)((shape & 0x80u) != 0 ? 1u : 0u);
    uint32_t before = answers_waiting();
    bool full = fx_store.pending_count == BLOBS_ANSWERS;
    bool kept;
    fx_content(shape, 0, (uint32_t)put.len, body);
    kept = blobs_put(&fx_store, &put, hash);
    require(full || answers_waiting() - before == (kept ? 1u : 0u));
    if (!kept) return;
    require(put.system == INK || put.system == PAD);
    require(put.kind == KIND_STORED || (put.system == INK && put.kind == OTHER_STORED));
    memcpy(kept_hashes[kept_count % KEPT], hash, IO_HASH_BYTES);
    kept_count++;
    if (blob_dir_alive()) require(fx_file_is(hash, body, (uint32_t)put.len));
}

static void arm_fault(fuzz_bytes *bytes) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_RENAME_IO, SIMFS_FAULT_TORN_APPEND,
                                               SIMFS_FAULT_CRASH, SIMFS_FAULT_NO_SPACE, SIMFS_FAULT_DIE};
    uint8_t shape = next_byte(bytes);
    uint64_t arg = 1u + next_byte(bytes) % 12u;
    if (kinds[shape % 6u] == SIMFS_FAULT_NO_SPACE) arg = (uint64_t)next_byte(bytes) * 4096u;
    fx_fault(kinds[shape % 6u], arg);
}

static void restart(void) {
    require(fx_run());
    require(simfs_revive(&fx_blob_fs));
    check_directory();
    require(fx_restart());
    check_directory();
}

static void write_through_the_host(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    if (!fx_push_write(shape & 1u, (shape >> 1) % STREAMS_USED, shape, (shape >> 4) % (FIXTURE_WRITE_PARTS + 1u))) return;
    require(fx_run());
}

static void read_a_kept_blob(fuzz_bytes *bytes) {
    check_window(kept_hashes[next_byte(bytes) % KEPT]);
}

static void turn_the_driver(fuzz_bytes *bytes) {
    static const uint32_t aways[] = {0, 1, 1000, 60000, BLOBS_STREAM_IDLE_MS - 1u, BLOBS_STREAM_IDLE_MS, UINT32_MAX};
    uint8_t shape = next_byte(bytes);
    uint32_t away = (shape & 0x80u) != 0 ? (uint32_t)next_wide(bytes) : aways[(shape >> 1) % 7u];
    uint32_t before = answers_waiting();
    uint32_t open = streams_open();
    bool full = fx_store.pending_count + open > BLOBS_ANSWERS;
    blobs_stream slots[BLOBS_STREAMS];
    memcpy(slots, fx_store.streams, sizeof slots);
    fx_turn_after(away, (shape & 1u) != 0);
    check_idle_after_turn(away, slots);
    require(full || answers_waiting() + streams_open() == before + open);
}

static void close_an_open_stream(fuzz_bytes *bytes) {
    const blobs_stream *slot = &fx_store.streams[next_byte(bytes) % BLOBS_STREAMS];
    if (slot->state == 0) return;
    record.system = slot->system;
    fx_close_record(&record, slot->stream, slot->parts, slot->received);
    record.kind = slot->row == 2 ? OTHER_CLOSE : KIND_CLOSE;
    record.again = false;
    deliver_counted();
}

static void check_streams_end(void) {
    fx_turn_after(BLOBS_STREAM_IDLE_MS, false);
    for (uint32_t index = 0; index < BLOBS_STREAMS; index++) require(fx_store.streams[index].state == 0);
    require(fx_run());
    check_directory();
}

static void run_the_host(fuzz_bytes *bytes) {
    (void)bytes;
    require(fx_run());
}

static void restart_after(fuzz_bytes *bytes) {
    (void)bytes;
    if (restarts == RESTARTS_MOST) return;
    restarts++;
    restart();
}

static void (*const operations[OPERATION_KINDS])(fuzz_bytes *) = {
    deliver_part, deliver_close, deliver_raw, put_blob, read_a_kept_blob, turn_the_driver, run_the_host, arm_fault,
    restart_after, write_through_the_host, close_an_open_stream};

static void apply(fuzz_bytes *bytes) {
    operations[next_byte(bytes) % OPERATION_KINDS](bytes);
}

static void prepare(void) {
    fx_check_states = false;
    fx_reset();
    require(fx_start());
    fx_save();
    fx_reset();
    require(fx_start());
    require(fx_same());
    prepared = true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    if (!prepared) prepare();
    for (uint32_t index = 0; index < KEPT; index++) memset(kept_hashes[index], 0, sizeof kept_hashes[index]);
    kept_count = 0;
    restarts = 0;
    fx_restore();
    shadow_sync();
    for (uint32_t count = 0; count < OPERATIONS_MAX && bytes.position < bytes.size; count++) {
        apply(&bytes);
        check_directory();
        shadow_sync();
    }
    check_streams_end();
    return 0;
}
