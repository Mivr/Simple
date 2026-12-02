#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum {
    SMALL = 64,
    SEED = 5,
    NAME_ROOM = 65,
    READ_STORED = EV_SCOPE_KINDS + 0,
    READ_ASK = EV_SCOPE_KINDS + 1,
    READ_SEEN = EV_SCOPE_KINDS + 2,
    READ_UNUSED_PART = EV_SCOPE_KINDS + 3,
    READ_UNUSED_CLOSE = EV_SCOPE_KINDS + 4,
    READ_HASHES = 3,
    SAMPLE = 16,
    READ_MEMORY_BYTES = 1024 * 1024,
    READ_STEP_BYTES = EV_MAX_EVENT_BYTES + 4096,
    READ_TABLE = 16
};

typedef struct {
    uint32_t reads;
    uint32_t reserved;
    unsigned char hashes[READ_HASHES][IO_HASH_BYTES];
} read_ask;

typedef struct {
    uint32_t index;
    uint32_t bytes;
    unsigned char sample[SAMPLE];
} read_seen;

typedef struct {
    uint64_t refused;
    uint64_t reason;
    uint64_t seen;
    uint64_t stored;
} read_book;

typedef struct {
    uint32_t records;
    uint32_t hits;
    unsigned char third[SAMPLE];
    unsigned char samples[READ_HASHES][SAMPLE];
} read_outlet;

static unsigned char content[BLOBS_BYTES_MAX + 2];
static unsigned char changed[BLOBS_BYTES_MAX + 2];
static unsigned char hash[IO_HASH_BYTES];
static char name[NAME_ROOM];
static unsigned char contents[READ_HASHES][SMALL];
static unsigned char hashes[READ_HASHES][IO_HASH_BYTES];
static read_book book;
static read_outlet outlet;
static uint32_t window_calls;
static bool lock_taken;
static rawfile_guard guard;
static evplan_kind kinds[READ_TABLE];
static evplan_ref refs[READ_TABLE];
static evplan_instance instances[READ_TABLE];
static _Alignas(8) unsigned char memory[READ_MEMORY_BYTES];
static _Alignas(8) unsigned char scratch[8];

static bool start_with_blob(uint32_t len) {
    blobs_put_request put = {.system = INK, .source = IO_SOURCE_DRIVER, .bytes = content, .len = len};
    fx_reset();
    fx_content(SEED, 0, len, content);
    fx_hash(content, len, hash);
    fx_name_of(hash, name);
    if (!fx_start()) return false;
    return blobs_put(&fx_store, &put, hash);
}

static bool reads_absent(void) {
    uint32_t bytes = 7;
    const unsigned char *window = blobs_window(&fx_store, hash, &bytes);
    return window == NULL && bytes == 0;
}

static void t_a_stored_blob_reads_back_with_its_length(ctest_t *test) {
    uint64_t steps;
    CHECK(test, start_with_blob(SMALL));
    steps = simfs_steps(&fx_blob_fs);
    CHECK(test, fx_reads_right(hash, content, SMALL));
    CHECK(test, fx_reads_right(hash, content, SMALL));
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs), steps);
}

static void t_a_file_with_one_changed_byte_reads_as_absent(ctest_t *test) {
    uint32_t absent = 0;
    CHECK(test, start_with_blob(SMALL));
    for (uint32_t index = 0; index < SMALL; index++) {
        memcpy(changed, content, SMALL);
        changed[index] ^= (unsigned char)(1u << (index % 8));
        CHECK(test, fx_write_file(name, changed, SMALL));
        absent += reads_absent() ? 1u : 0u;
    }
    CHECK_EQ_U64(test, absent, SMALL);
    CHECK(test, fx_write_file(name, content, SMALL));
    CHECK(test, fx_reads_right(hash, content, SMALL));
}

static void t_a_truncated_or_empty_file_reads_as_absent(ctest_t *test) {
    uint32_t absent = 0;
    CHECK(test, start_with_blob(SMALL));
    for (uint32_t len = 0; len < SMALL; len++) {
        CHECK(test, fx_write_file(name, content, len));
        absent += reads_absent() ? 1u : 0u;
    }
    CHECK_EQ_U64(test, absent, SMALL);
}

static void t_a_longer_file_reads_as_absent(ctest_t *test) {
    CHECK(test, start_with_blob(SMALL));
    memcpy(changed, content, SMALL);
    changed[SMALL] = 0;
    CHECK(test, fx_write_file(name, changed, SMALL + 1));
    CHECK(test, reads_absent());
    CHECK(test, start_with_blob(BLOBS_BYTES_MAX));
    CHECK(test, fx_reads_right(hash, content, BLOBS_BYTES_MAX));
    CHECK(test, fx_write_file(name, content, BLOBS_BYTES_MAX + 1));
    CHECK(test, reads_absent());
}

static void t_a_missing_file_reads_as_absent(ctest_t *test) {
    ports_kfs_t files;
    CHECK(test, start_with_blob(SMALL));
    files = simfs_port(&fx_blob_fs);
    CHECK_EQ_U64(test, files.ops->remove(files.ctx, (core_str_t){.ptr = name, .len = 64}), PORTS_KFS_OK);
    CHECK(test, reads_absent());
    hash[0] ^= 1u;
    CHECK(test, reads_absent());
}

static void t_a_read_the_directory_cannot_answer_reads_as_absent(ctest_t *test) {
    CHECK(test, start_with_blob(SMALL));
    fx_fault(SIMFS_FAULT_DIE, 1);
    CHECK(test, !fx_write_file("zzz", content, 1));
    CHECK(test, reads_absent());
    CHECK(test, simfs_revive(&fx_blob_fs));
    CHECK(test, fx_reads_right(hash, content, SMALL));
}

static void t_the_empty_blob_reads_as_present_with_length_zero(ctest_t *test) {
    uint32_t bytes = 7;
    CHECK(test, start_with_blob(0));
    CHECK(test, blobs_window(&fx_store, hash, &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, fx_write_file(name, content, 1));
    CHECK(test, reads_absent());
}

static void t_missing_arguments_read_as_absent(ctest_t *test) {
    uint32_t bytes = 7;
    CHECK(test, start_with_blob(SMALL));
    CHECK(test, blobs_window(&fx_store, NULL, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, blobs_window(&fx_store, hash, NULL) == NULL);
    bytes = 7;
    CHECK(test, blobs_window(NULL, hash, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
}

static void t_a_window_stays_valid_through_the_next_read(ctest_t *test) {
    unsigned char other_hash[IO_HASH_BYTES];
    blobs_put_request put = {.system = INK, .source = IO_SOURCE_DRIVER, .bytes = changed, .len = SMALL};
    uint32_t first_bytes = 0;
    uint32_t second_bytes = 0;
    const unsigned char *first;
    const unsigned char *second;
    CHECK(test, start_with_blob(SMALL));
    fx_content(SEED + 1, 0, SMALL, changed);
    CHECK(test, blobs_put(&fx_store, &put, other_hash));
    first = blobs_window(&fx_store, hash, &first_bytes);
    second = blobs_window(&fx_store, other_hash, &second_bytes);
    CHECK(test, first != NULL && second != NULL && first != second);
    CHECK_EQ_MEM(test, first, first_bytes, content, SMALL);
    CHECK_EQ_MEM(test, second, second_bytes, changed, SMALL);
    CHECK(test, blobs_window(&fx_store, other_hash, &second_bytes) == first);
}

static void t_a_handler_reads_the_blob_its_event_names_through_the_host(ctest_t *test) {
    uint64_t sum = 0;
    fx_reset();
    CHECK(test, fx_start());
    CHECK(test, fx_push_write(PAD, 41, SEED, FIXTURE_WRITE_PARTS));
    CHECK(test, fx_run());
    fx_content(SEED, 0, FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES, content);
    for (uint32_t index = 0; index < FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES; index++) sum += content[index];
    CHECK_EQ_U64(test, fx_scribe[PAD].seen, 1);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_seen.found, 1);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_seen.bytes, FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_seen.sum, sum);
    CHECK_EQ_U64(test, fx_scribe[PAD].answered, 1);
    CHECK_EQ_U64(test, fx_outlets.delivered, FIXTURE_WRITE_PARTS + 1);
}

static const ev_field ask_fields[] = {
    {.name = "reads", .scalar = EV_U32, .offset = offsetof(read_ask, reads), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .offset = offsetof(read_ask, reserved), .count = 1},
    {.name = "hashes", .scalar = EV_U8, .offset = offsetof(read_ask, hashes), .count = READ_HASHES * IO_HASH_BYTES},
};

static const ev_field seen_fields[] = {
    {.name = "index", .scalar = EV_U32, .offset = offsetof(read_seen, index), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(read_seen, bytes), .count = 1},
    {.name = "sample", .scalar = EV_U8, .offset = offsetof(read_seen, sample), .count = SAMPLE},
};

static const ev_entry ask_entry = {.name = "read.ask", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(read_ask), .fields = ask_fields, .field_count = 3};

static const ev_entry seen_entry = {.name = "read.seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                    .fixed_bytes = sizeof(read_seen), .fields = seen_fields, .field_count = 3};

static const ev_entry *const read_entries[] = {&io_blob_stored_entry, &ask_entry, &seen_entry};

static const ev_catalog *const read_libraries[] = {&io_library};

static const ev_catalog read_catalog = {.name = "reader.read", .scope = 1, .entries = read_entries, .entry_count = 3,
                                        .libraries = read_libraries, .library_count = 1};

static void keeper_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    read_ask ask;
    memcpy(&ask, payload, sizeof ask);
    (void)head;
    for (uint32_t index = 0; index < ask.reads && index < READ_HASHES; index++) {
        read_seen seen = {.index = index};
        const unsigned char *window = ev_view_blob(view, ask.hashes[index], &seen.bytes);
        unsigned char *place;
        if (window != NULL) memcpy(seen.sample, window, SAMPLE);
        place = ev_reserve(out, READ_SEEN, sizeof seen);
        if (place == NULL) return;
        memcpy(place, &seen, sizeof seen);
        ev_commit(out);
    }
}

static void keeper_fold(void *state, const ev_head *head, const unsigned char *payload) {
    read_book *kept = state;
    ev_step_refused refused;
    if (head->kind == READ_SEEN) kept->seen++;
    if (head->kind == READ_STORED) kept->stored++;
    if (head->kind != EV_KIND_STEP_REFUSED) return;
    memcpy(&refused, payload, sizeof refused);
    kept->refused++;
    kept->reason = refused.reason;
}

static const ev_emit keeper_emits[] = {{.kind = READ_SEEN, .most = READ_HASHES, .entry = &seen_entry}};

static const ev_handler keeper_handlers[] = {
    {.kind = READ_ASK, .least = sizeof(read_ask), .entry = &ask_entry, .handle = keeper_on_ask,
     .emits = keeper_emits, .emit_count = 1},
};

static const ev_fold keeper_folds[] = {
    {.kind = READ_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry, .fold = keeper_fold},
    {.kind = READ_SEEN, .least = sizeof(read_seen), .entry = &seen_entry, .fold = keeper_fold},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = keeper_fold},
};

static const ev_selector keeper_selectors[] = {
    {.name = "read.book", .offset = 0, .bytes = sizeof(read_book), .folds = keeper_folds, .fold_count = 3},
};

static const ev_module keeper_module = {.name = "read.keeper", .handlers = keeper_handlers, .handler_count = 1,
                                        .selectors = keeper_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(read_book)};

static const ev_instance keeper_instances[] = {
    {.module = &keeper_module, .state = &book, .state_bytes = sizeof(read_book)},
};

static const ev_subsystem keeper_subsystems[] = {
    {.name = "read", .catalog = &read_catalog, .instances = keeper_instances, .instance_count = 1},
};

static const ev_kind_ref read_inputs[] = {{.kind = READ_ASK, .entry = &ask_entry},
                                          {.kind = READ_STORED, .entry = &io_blob_stored_entry}};

static const ev_kind_ref read_outlets[] = {{.kind = READ_SEEN, .entry = &seen_entry}};

static const ev_system reader_system = {.name = "reader", .subsystems = keeper_subsystems, .subsystem_count = 1,
                                        .inputs = read_inputs, .input_count = 2, .outlets = read_outlets,
                                        .outlet_count = 1, .step_bytes = READ_STEP_BYTES,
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
    read_outlet *seen = context;
    read_seen record;
    if (delivery->head.kind != READ_SEEN || delivery->head.len != sizeof record) return true;
    memcpy(&record, delivery->payload, sizeof record);
    if (memcmp(record.sample, seen->third, SAMPLE) == 0) seen->hits++;
    if (record.index < READ_HASHES) memcpy(seen->samples[record.index], record.sample, SAMPLE);
    seen->records++;
    return true;
}

static const unsigned char *counting_window(void *context, const unsigned char *wanted, uint32_t *bytes) {
    window_calls++;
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
    config.wall = simclock_wall_port(&fx_clock);
    config.random = (ports_random_t){.ops = &random_ops, .ctx = NULL};
    config.outlet = (evhost_outlet){.context = &outlet, .deliver = take_outlet};
    config.guard = &guard;
    config.tables = (evplan_tables){kinds, READ_TABLE, refs, READ_TABLE, instances, READ_TABLE};
    config.memory = (evhost_memory){.bytes = memory, .size = sizeof memory};
    config.scratch = scratch;
    config.scratch_bytes = sizeof scratch;
    config.group_bytes = READ_STEP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.block_bytes = 512;
    config.group_steps = 8;
    config.refusal_limit = 64;
    config.reserve_bytes = (uint64_t)INK_INBOX_INPUTS * READ_STEP_BYTES;
    config.check_states = true;
    return config;
}

static bool open_reader_host(void) {
    blobs_config config;
    evhost_config hosting = reader_host_config();
    fx_reset();
    fx_kinds[0] = (blobs_kinds){.system = INK, .part_kind = READ_UNUSED_PART, .close_kind = READ_UNUSED_CLOSE,
                                .stored_kind = READ_STORED};
    fx_kind_count = 1;
    memset(&book, 0, sizeof book);
    memset(&outlet, 0, sizeof outlet);
    memset(&guard, 0, sizeof guard);
    window_calls = 0;
    lock_taken = false;
    config = fx_config();
    if (!blobs_init(&fx_store, &config)) return false;
    evhost_set_blobs(&fx_host, counting_window, &fx_store);
    return evhost_open(&fx_host, &hosting, NULL) == EVHOST_OK;
}

static bool put_three(void) {
    for (uint32_t index = 0; index < READ_HASHES; index++) {
        blobs_put_request put = {.system = INK, .source = IO_SOURCE_DRIVER, .bytes = contents[index], .len = SMALL};
        fx_content(SEED + index, 0, SMALL, contents[index]);
        if (!blobs_put(&fx_store, &put, hashes[index])) return false;
    }
    memcpy(outlet.third, contents[2], SAMPLE);
    return true;
}

static bool push_ask(uint32_t reads) {
    read_ask ask = {.reads = reads};
    evhost_input input = {.system = INK, .kind = READ_ASK, .len = sizeof ask, .payload = &ask};
    memcpy(ask.hashes, hashes, sizeof ask.hashes);
    return evhost_push(&fx_host, &input) == EVHOST_OK && fx_run();
}

static const read_book *kept_book(void) {
    uint32_t bytes = 0;
    uint16_t selector = evhost_selector(&fx_host, INK, "read.book");
    const void *state = evhost_state(&fx_host, INK, selector, &bytes);
    return bytes == sizeof(read_book) ? state : NULL;
}

static void t_a_third_window_reads_nothing_not_wrong_bytes(ctest_t *test) {
    const read_book *kept;
    CHECK(test, open_reader_host());
    CHECK(test, put_three());
    CHECK(test, push_ask(3));
    CHECK_EQ_U64(test, window_calls, 2);
    kept = kept_book();
    CHECK(test, kept != NULL);
    if (kept == NULL) return;
    CHECK_EQ_U64(test, kept->refused, 1);
    CHECK_EQ_U64(test, kept->reason, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, kept->seen, 0);
    CHECK_EQ_U64(test, outlet.records, 0);
    CHECK_EQ_U64(test, outlet.hits, 0);
    CHECK(test, push_ask(2));
    CHECK_EQ_U64(test, window_calls, 4);
    CHECK_EQ_U64(test, outlet.records, 2);
    CHECK_EQ_U64(test, outlet.hits, 0);
    CHECK_EQ_MEM(test, outlet.samples[0], SAMPLE, contents[0], SAMPLE);
    CHECK_EQ_MEM(test, outlet.samples[1], SAMPLE, contents[1], SAMPLE);
}

CTEST_SUITE("blobs_window",
            {"a_stored_blob_reads_back_with_its_length", t_a_stored_blob_reads_back_with_its_length},
            {"a_file_with_one_changed_byte_reads_as_absent", t_a_file_with_one_changed_byte_reads_as_absent},
            {"a_truncated_or_empty_file_reads_as_absent", t_a_truncated_or_empty_file_reads_as_absent},
            {"a_longer_file_reads_as_absent", t_a_longer_file_reads_as_absent},
            {"a_missing_file_reads_as_absent", t_a_missing_file_reads_as_absent},
            {"a_read_the_directory_cannot_answer_reads_as_absent", t_a_read_the_directory_cannot_answer_reads_as_absent},
            {"the_empty_blob_reads_as_present_with_length_zero", t_the_empty_blob_reads_as_present_with_length_zero},
            {"missing_arguments_read_as_absent", t_missing_arguments_read_as_absent},
            {"a_window_stays_valid_through_the_next_read", t_a_window_stays_valid_through_the_next_read},
            {"a_handler_reads_the_blob_its_event_names_through_the_host",
             t_a_handler_reads_the_blob_its_event_names_through_the_host},
            {"a_third_window_reads_nothing_not_wrong_bytes", t_a_third_window_reads_nothing_not_wrong_bytes})
