#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/tests/reader.h"

enum { READER_MEMORY_BYTES = 1024 * 1024, READER_STEP_BYTES = EV_MAX_EVENT_BYTES + 4096, READER_TABLE = 16 };

typedef struct reader_ask_record {
    uint32_t reads;
    uint32_t reserved;
    unsigned char hashes[READER_HASHES][IO_HASH_BYTES];
} reader_ask_record;

typedef struct reader_seen_record {
    uint32_t index;
    uint32_t bytes;
    unsigned char sample[READER_SAMPLE];
} reader_seen_record;

reader_outlet reader_seen;
uint32_t reader_window_calls;
unsigned char reader_contents[READER_HASHES][READER_BLOB_BYTES];
unsigned char reader_hashes[READER_HASHES][IO_HASH_BYTES];

static reader_book book;
static bool lock_taken;
static rawfile_guard guard;
static evplan_kind kinds[READER_TABLE];
static evplan_ref refs[READER_TABLE];
static evplan_instance instances[READER_TABLE];
static _Alignas(8) unsigned char memory[READER_MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[8];

static const ev_field ask_fields[] = {
    {.name = "reads", .scalar = EV_U32, .offset = offsetof(reader_ask_record, reads), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .offset = offsetof(reader_ask_record, reserved), .count = 1},
    {.name = "hashes", .scalar = EV_U8, .offset = offsetof(reader_ask_record, hashes),
     .count = READER_HASHES * IO_HASH_BYTES},
};

static const ev_field seen_fields[] = {
    {.name = "index", .scalar = EV_U32, .offset = offsetof(reader_seen_record, index), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(reader_seen_record, bytes), .count = 1},
    {.name = "sample", .scalar = EV_U8, .offset = offsetof(reader_seen_record, sample), .count = READER_SAMPLE},
};

static const ev_entry ask_entry = {.name = "read.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(reader_ask_record), .fields = ask_fields, .field_count = 3};

static const ev_entry seen_entry = {.name = "read.seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(reader_seen_record), .fields = seen_fields, .field_count = 3};

static const ev_entry *const read_entries[] = {&io_blob_stored_entry, &ask_entry, &seen_entry};

static const ev_catalog *const read_libraries[] = {&io_library};

static const ev_catalog read_catalog = {.name = "reader.read", .scope = 1, .entries = read_entries, .entry_count = 3,
                                        .libraries = read_libraries, .library_count = 1};

static bool emit_seen(ev_out *out, const reader_seen_record *seen) {
    unsigned char *place = ev_reserve(out, READER_SEEN, sizeof *seen);
    if (place == NULL) return false;
    memcpy(place, seen, sizeof *seen);
    ev_commit(out);
    return true;
}

static void keeper_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    reader_ask_record ask;
    reader_seen_record seen[READER_HASHES];
    const unsigned char *windows[READER_HASHES] = {NULL, NULL, NULL};
    uint32_t reads;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    memset(seen, 0, sizeof seen);
    reads = ask.reads < READER_HASHES ? ask.reads : READER_HASHES;
    for (uint32_t index = 0; index < reads; index++) {
        seen[index].index = index;
        windows[index] = ev_view_blob(view, ask.hashes[index], &seen[index].bytes);
    }
    for (uint32_t index = 0; index < reads; index++) {
        if (windows[index] != NULL) memcpy(seen[index].sample, windows[index], READER_SAMPLE);
        if (!emit_seen(out, &seen[index])) return;
    }
}

static void keeper_fold(void *state, const ev_head *head, const unsigned char *payload) {
    reader_book *kept = state;
    ev_step_refused refused;
    if (head->kind == READER_SEEN) kept->seen++;
    if (head->kind == READER_STORED) kept->stored++;
    if (head->kind != EV_KIND_STEP_REFUSED) return;
    memcpy(&refused, payload, sizeof refused);
    kept->refused++;
    kept->reason = refused.reason;
    kept->kind = refused.kind;
    kept->emit_kind = refused.emit_kind;
}

static const ev_emit keeper_emits[] = {{.kind = READER_SEEN, .most = READER_HASHES, .entry = &seen_entry}};

static const ev_handler keeper_handlers[] = {
    {.kind = READER_ASK, .least = sizeof(reader_ask_record), .entry = &ask_entry, .handle = keeper_on_ask,
     .emits = keeper_emits, .emit_count = 1},
};

static const ev_fold keeper_folds[] = {
    {.kind = READER_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = keeper_fold},
    {.kind = READER_SEEN, .least = sizeof(reader_seen_record), .entry = &seen_entry, .fold = keeper_fold},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = keeper_fold},
};

static const ev_selector keeper_selectors[] = {
    {.name = "read.book", .offset = 0, .bytes = sizeof(reader_book), .folds = keeper_folds, .fold_count = 3},
};

static const ev_module keeper_module = {.name = "read.keeper", .handlers = keeper_handlers, .handler_count = 1,
                                        .selectors = keeper_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(reader_book)};

static const ev_instance keeper_instances[] = {
    {.module = &keeper_module, .state = &book, .state_bytes = sizeof(reader_book)},
};

static const ev_subsystem keeper_subsystems[] = {
    {.name = "read", .catalog = &read_catalog, .instances = keeper_instances, .instance_count = 1},
};

static const ev_kind_ref read_inputs[] = {{.kind = READER_ASK, .entry = &ask_entry},
                                          {.kind = READER_STORED, .entry = &io_blob_stored_entry}};

static const ev_kind_ref read_outlets[] = {{.kind = READER_SEEN, .entry = &seen_entry}};

static const ev_system reader_system = {.name = "reader", .subsystems = keeper_subsystems, .subsystem_count = 1,
                                        .inputs = read_inputs, .input_count = 2, .outlets = read_outlets,
                                        .outlet_count = 1, .step_bytes = READER_STEP_BYTES,
                                        .inbox_bytes = FIXTURE_INBOX_BYTES, .inbox_inputs = INK_INBOX_INPUTS};

static const ev_system *const reader_systems[] = {&reader_system};

static const ev_application reader_application = {.name = "reader", .systems = reader_systems, .system_count = 1};

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (lock_taken) return PORTS_LOCK_E_BUSY;
    lock_taken = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    lock_taken = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return lock_taken;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static ports_random_err_t random_fill(void *context, void *bytes, size_t count) {
    (void)context;
    memset(bytes, 0x5A, count);
    return PORTS_RANDOM_OK;
}

static const ports_random_ops_t random_ops = {.fill = random_fill};

static bool take_outlet(void *context, const evhost_delivery *delivery) {
    reader_outlet *seen = context;
    reader_seen_record record;
    if (delivery->head.kind != READER_SEEN || delivery->head.len != sizeof record) return true;
    memcpy(&record, delivery->payload, sizeof record);
    if (memcmp(record.sample, seen->third, READER_SAMPLE) == 0) seen->hits++;
    if (record.index < READER_HASHES) memcpy(seen->samples[record.index], record.sample, READER_SAMPLE);
    seen->records++;
    return true;
}

static const unsigned char *counting_window(void *context, const unsigned char *wanted, uint32_t *bytes) {
    reader_window_calls++;
    return blobs_window(context, wanted, bytes);
}

static evhost_config reader_host_config(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &reader_application;
    config.files = simfs_port(&fx_event_fs);
    config.file_name = (core_str_t){.ptr = "events", .len = 6};
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = NULL};
    config.lock_key = (core_str_t){.ptr = "events.lock", .len = 11};
    config.wall = simclock_wall_port(&blobs_fx_clock);
    config.random = (ports_random_t){.ops = &random_ops, .ctx = NULL};
    config.outlet = (evhost_outlet){.context = &reader_seen, .deliver = take_outlet};
    config.guard = &guard;
    config.tables = (evplan_tables){kinds, READER_TABLE, refs, READER_TABLE, instances, READER_TABLE};
    config.memory = (evhost_memory){.bytes = memory, .size = sizeof memory};
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.group_bytes = READER_STEP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = 512;
    config.group_steps = 8;
    config.refusal_limit = 64;
    config.reserve_bytes = (uint64_t)INK_INBOX_INPUTS * READER_STEP_BYTES;
    config.check_states = true;
    return config;
}

bool reader_open(void) {
    blobs_config config;
    evhost_config hosting = reader_host_config();
    fx_reset();
    fx_kinds[0] = (blobs_kinds){.system = INK, .part_kind = READER_UNUSED_PART, .close_kind = READER_UNUSED_CLOSE,
                                .stored_kind = READER_STORED};
    fx_kind_count = 1;
    memset(&book, 0, sizeof book);
    memset(&reader_seen, 0, sizeof reader_seen);
    memset(&guard, 0, sizeof guard);
    reader_window_calls = 0;
    lock_taken = false;
    config = blobs_fx_config();
    if (!blobs_init(&fx_store, &config)) return false;
    evhost_set_blobs(&fx_host, counting_window, &fx_store);
    return evhost_open(&fx_host, &hosting, NULL) == EVHOST_OK;
}

bool reader_put_three(void) {
    for (uint32_t index = 0; index < READER_HASHES; index++) {
        blobs_put_request put = {.system = INK, .kind = READER_STORED, .source = IO_SOURCE_DRIVER,
                                 .bytes = reader_contents[index], .len = READER_BLOB_BYTES};
        fx_content(READER_SEED + index, 0, READER_BLOB_BYTES, reader_contents[index]);
        if (!blobs_put(&fx_store, &put, reader_hashes[index])) return false;
    }
    memcpy(reader_seen.third, reader_contents[2], READER_SAMPLE);
    return true;
}

bool reader_ask(uint32_t reads) {
    reader_ask_record ask = {.reads = reads};
    evhost_input input = {.system = INK, .kind = READER_ASK, .len = sizeof ask, .payload = &ask};
    for (uint32_t index = 0; index < READER_HASHES; index++) memcpy(ask.hashes[index], reader_hashes[index], IO_HASH_BYTES);
    return evhost_push(&fx_host, &input) == EVHOST_OK && fx_run();
}

const reader_book *reader_kept_book(void) {
    uint32_t bytes = 0;
    uint16_t selector = evhost_selector(&fx_host, INK, "read.book");
    const void *state = evhost_state(&fx_host, INK, selector, &bytes);
    return bytes == sizeof(reader_book) ? state : NULL;
}
