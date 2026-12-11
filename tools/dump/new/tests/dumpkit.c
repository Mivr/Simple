#include <stdlib.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "tools/convert/books/books_convert.h"
#include "tools/convert/front/front_convert.h"
#include "tools/convert/money/money_convert.h"
#include "tools/convert/venue/venue_convert.h"
#include "tools/dump/new/fixture/dumpfixture.h"
#include "tools/dump/new/money/dump_money.h"
#include "tools/dump/new/tests/dumpkit.h"

enum {
    FILES = 4,
    DATA_BYTES = 16777216,
    STORAGE_BYTES = DATA_BYTES + 65536,
    CONVERT_BYTES = 18874368,
    MOVED_BYTES = 8388608,
    REPLAY_BYTES = 9437184,
    STORE_TEXT = 4194304,
    STORE_LINES = 16384,
    RNG_SEED = 29,
    LOG_HEADER_BYTES = 32,
    LOG_MODE = 0600,
    STORE_LINE_BYTES = 8193,
    SEED_ROOM_BYTES = 1048576,
    MAPPINGS = 4
};

typedef struct line_store {
    char text[STORE_TEXT];
    size_t offsets[STORE_LINES];
    size_t count;
    size_t used;
    bool overflow;
} line_store;

static convert frame;
static venue_convert venue;
static front_convert notifications;
static money_convert money;
static bool money_printer = true;
static books_convert books;
static simfs_t old_fs;
static simfs_t new_fs;
static simrng_t rng;
static convert_mapping mappings[MAPPINGS];
static dump_new_work work;
static line_store new_lines;
static line_store derived_lines;
static unsigned dump_families;
static size_t initial_lines;
static size_t initial_equal;
static size_t outside_initial;
static size_t outside_initial_equal;
static _Alignas(16) unsigned char old_storage[STORAGE_BYTES];
static _Alignas(16) unsigned char new_storage[STORAGE_BYTES];
static _Alignas(16) unsigned char convert_memory[CONVERT_BYTES];
static _Alignas(16) unsigned char moved[MOVED_BYTES];
static _Alignas(16) unsigned char replay_memory[REPLAY_BYTES];
static const char new_name[] = "events";
static const char old_name[] = "club.dlog";
static char golden_line[STORE_LINE_BYTES];
static unsigned char seed_room[SEED_ROOM_BYTES];

static core_str_t name_of(const char *text) {
    return (core_str_t){text, strlen(text)};
}

bool dumpkit_reset(void) {
    bool ready = simfs_init(&old_fs, old_storage, sizeof old_storage, FILES, DATA_BYTES);
    ready = simfs_init(&new_fs, new_storage, sizeof new_storage, FILES, DATA_BYTES) && ready;
    simrng_seed(&rng, RNG_SEED);
    venue_convert_reset(&venue);
    mappings[0] = venue_convert_mapping(&venue);
    dump_families = DUMP_NEW_PHASE3;
    front_convert_reset(&notifications, FRONT_CONVERT_SYSTEM);
    mappings[1] = front_convert_mapping(&notifications);
    money_convert_reset(&money);
    mappings[2] = money_convert_mapping(&money);
    books_convert_reset(&books);
    mappings[3] = books_convert_mapping(&books);
    return ready;
}

ports_kfs_t dumpkit_old_files(void) {
    return simfs_port(&old_fs);
}

ports_kfs_t dumpkit_new_files(void) {
    return simfs_port(&new_fs);
}

bool dumpkit_write_seed(const unsigned char *log, size_t bytes) {
    size_t kept = fixture_without_notify_head(log, bytes, seed_room, sizeof seed_room);
    return kept != 0 && dumpkit_write_old_log(seed_room, kept);
}

bool dumpkit_write_old_log(const void *bytes, size_t count) {
    ports_kfs_t files = simfs_port(&old_fs);
    return files.ops->replace(files.ctx, name_of(old_name), bytes, count, LOG_MODE) == PORTS_KFS_OK;
}

static ports_kfs_err_t move_file(void *context, core_str_t source, core_str_t target) {
    ports_kfs_t files = simfs_port(context);
    size_t bytes = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, source, moved, sizeof moved, &bytes);
    if (result == PORTS_KFS_OK) result = files.ops->replace(files.ctx, target, moved, bytes, LOG_MODE);
    if (result == PORTS_KFS_OK) result = files.ops->remove(files.ctx, source);
    return result;
}

static convert_config convert_settings(void) {
    convert_config config;
    memset(&config, 0, sizeof config);
    config.application = &club_application;
    config.old_files = simfs_port(&old_fs);
    config.old_name = name_of(old_name);
    config.files = simfs_port(&new_fs);
    config.name = name_of(new_name);
    config.mover = (convert_mover){move_file, &new_fs};
    config.random = simrng_port(&rng);
    config.mappings = mappings;
    config.mapping_count = MAPPINGS;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.tables = club_host.tables;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.memory = convert_memory;
    config.memory_bytes = convert_memory_bytes(&config);
    return config;
}

convert_rc dumpkit_convert(convert_report *report) {
    convert_config config = convert_settings();
    if (config.memory_bytes == 0 || config.memory_bytes > sizeof convert_memory) return CONVERT_ARG;
    return convert_run(&frame, &config, report);
}

static void clear_store(line_store *store) {
    store->count = 0;
    store->used = 0;
    store->overflow = false;
}

static bool keep_line(line_store *store, core_str_t line) {
    if (store->count == STORE_LINES || line.len + 1u > STORE_TEXT - store->used) {
        store->overflow = true;
        return false;
    }
    memcpy(store->text + store->used, line.ptr, line.len);
    store->text[store->used + line.len] = '\0';
    store->offsets[store->count++] = store->used;
    store->used += line.len + 1u;
    return true;
}

static bool ends_with(core_str_t line, const char *suffix) {
    size_t length = strlen(suffix);
    return line.len >= length && memcmp(line.ptr + line.len - length, suffix, length) == 0;
}

static char new_text[STORE_LINE_BYTES];

static const char *copy_line(core_str_t line) {
    memcpy(new_text, line.ptr, line.len);
    new_text[line.len] = '\0';
    return new_text;
}

static bool take_new(void *context, core_str_t line) {
    (void)context;
    if (line.len < sizeof new_text && dump_new_has_no_old_line(copy_line(line))) return keep_line(&derived_lines, line);
    if (!core_str_starts_with(line, core_str_from_cstr("initial "))) return keep_line(&new_lines, line);
    initial_lines++;
    if (ends_with(line, " initial=1")) initial_equal++;
    if (!core_str_starts_with(line, core_str_from_cstr("initial system=\"outside\" "))) return true;
    outside_initial++;
    if (ends_with(line, " initial=1")) outside_initial_equal++;
    return true;
}

dump_new_config dumpkit_new_config(ports_kfs_t files) {
    dump_new_config config;
    memset(&config, 0, sizeof config);
    config.application = &club_application;
    config.files = files;
    config.file_name = name_of(new_name);
    config.tables = club_host.tables;
    config.memory = replay_memory;
    config.memory_bytes = sizeof replay_memory;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.sink = (dump_new_sink){NULL, take_new};
    config.work = &work;
    config.families = dump_families;
    config.money = money_printer ? dump_money_print : NULL;
    return config;
}

dump_new_rc dumpkit_run_config(const dump_new_config *config, dump_new_report *report) {
    clear_store(&new_lines);
    clear_store(&derived_lines);
    initial_lines = 0;
    initial_equal = 0;
    outside_initial = 0;
    outside_initial_equal = 0;
    return dump_new_run(config, report);
}

dump_new_rc dumpkit_dump_new_on(ports_kfs_t files, dump_new_report *report) {
    dump_new_config config = dumpkit_new_config(files);
    return dumpkit_run_config(&config, report);
}

const evreplay *dumpkit_replay(void) {
    return &work.replay;
}

static bool convert_fixture(void) {
    convert_report report;
    size_t bytes = 0;
    const void *image = fixture_image(&bytes);
    return dumpkit_reset() && dumpkit_write_old_log(image, bytes) && dumpkit_convert(&report) == CONVERT_OK;
}

bool dumpkit_prepare_empty(void) {
    dump_fixture_start();
    return convert_fixture();
}

bool dumpkit_prepare_venue(void) {
    dump_fixture_start();
    fixture_people();
    fixture_feedback();
    fixture_shifts();
    fixture_contracts();
    fixture_notifications();
    if (!convert_fixture()) return false;
    dump_families = DUMP_NEW_VENUE;
    return true;
}

bool dumpkit_prepare_notify(void) {
    dump_fixture_start();
    fixture_people();
    fixture_notifications();
    fixture_notify_states();
    if (!convert_fixture()) return false;
    dump_families = DUMP_NEW_NOTIFY;
    return true;
}

bool dumpkit_prepare_money(void) {
    dump_fixture_start();
    fixture_sales();
    fixture_ledger();
    fixture_pos();
    fixture_bank();
    fixture_invoices();
    fixture_books();
    fixture_recon();
    fixture_month_end();
    fixture_money_raises();
    if (!convert_fixture()) return false;
    dump_families = DUMP_NEW_NOTIFY | DUMP_NEW_MONEY;
    return true;
}

bool dumpkit_prepare_rich(void) {
    dump_fixture_start();
    fixture_calendar();
    fixture_people();
    fixture_reservations();
    fixture_changes();
    return convert_fixture();
}

dump_new_rc dumpkit_dump_new(dump_new_report *report) {
    return dumpkit_dump_new_on(simfs_port(&new_fs), report);
}

size_t dumpkit_new_count(void) {
    return new_lines.count;
}

static const char *line_of(const line_store *store, size_t index) {
    return index < store->count ? store->text + store->offsets[index] : "";
}

const char *dumpkit_new_line(size_t index) {
    return line_of(&new_lines, index);
}

size_t dumpkit_derived_count(void) {
    return derived_lines.count;
}

const char *dumpkit_derived_line(size_t index) {
    return line_of(&derived_lines, index);
}

void dumpkit_set_money_printer(bool present) {
    money_printer = present;
}

void dumpkit_set_families(unsigned families) {
    dump_families = families;
}

size_t dumpkit_initial_count(void) {
    return initial_lines;
}

size_t dumpkit_outside_initial_count(void) {
    return outside_initial;
}

size_t dumpkit_outside_initial_equal_count(void) {
    return outside_initial_equal;
}

bool dumpkit_prepare_viva(uint32_t nights) {
    dump_fixture_start();
    fixture_viva_raises(nights);
    if (!convert_fixture()) return false;
    dump_families = DUMP_NEW_NOTIFY | DUMP_NEW_OUTSIDE;
    return true;
}

size_t dumpkit_initial_equal_count(void) {
    return initial_equal;
}

size_t dumpkit_no_difference(void) {
    return SIZE_MAX;
}

static size_t line_end(const unsigned char *golden, size_t length, size_t start) {
    size_t end = start;
    while (end < length && golden[end] != '\n') end++;
    return end;
}

size_t dumpkit_golden_count(const unsigned char *golden, size_t length) {
    size_t count = 0;
    for (size_t start = 0; start < length; start = line_end(golden, length, start) + 1u) count++;
    return count;
}

const char *dumpkit_golden_line(const unsigned char *golden, size_t length, size_t index) {
    size_t start = 0;
    size_t found = 0;
    golden_line[0] = '\0';
    while (start < length) {
        size_t end = line_end(golden, length, start);
        if (found++ == index && end - start < sizeof golden_line) {
            memcpy(golden_line, golden + start, end - start);
            golden_line[end - start] = '\0';
            return golden_line;
        }
        start = end + 1u;
    }
    return golden_line;
}

size_t dumpkit_first_difference(const unsigned char *golden, size_t length) {
    size_t total = dumpkit_golden_count(golden, length);
    size_t common = total < new_lines.count ? total : new_lines.count;
    for (size_t index = 0; index < common; index++) {
        if (strcmp(dumpkit_golden_line(golden, length, index), line_of(&new_lines, index)) != 0) return index;
    }
    return total == new_lines.count ? SIZE_MAX : common;
}

static size_t count_in(const line_store *store, const char *prefix) {
    size_t found = 0;
    for (size_t index = 0; index < store->count; index++) {
        if (strncmp(line_of(store, index), prefix, strlen(prefix)) == 0) found++;
    }
    return found;
}

size_t dumpkit_count_prefix(const char *prefix) {
    return count_in(&new_lines, prefix) + count_in(&derived_lines, prefix);
}

uint32_t dumpkit_new_checksum(size_t *bytes) {
    ports_kfs_t files = simfs_port(&new_fs);
    *bytes = 0;
    if (files.ops->read_all(files.ctx, name_of(new_name), moved, sizeof moved, bytes) != PORTS_KFS_OK) return 0;
    return rawfile_crc32c(moved, *bytes);
}

bool dumpkit_append_to_new(const void *bytes, size_t count) {
    ports_kfs_t files = simfs_port(&new_fs);
    return files.ops->append_sync(files.ctx, name_of(new_name), bytes, count) == PORTS_KFS_OK;
}

uint64_t dumpkit_new_fsyncs(void) {
    return simfs_fsyncs(&new_fs);
}

size_t dumpkit_new_names(char *into, size_t capacity) {
    ports_kfs_t files = simfs_port(&new_fs);
    static ports_kfs_dirent_t entries[FILES];
    uint32_t count = 0;
    bool more = false;
    size_t used = 0;
    if (files.ops->list(files.ctx, name_of(""), entries, FILES, &count, &more) != PORTS_KFS_OK || more) return SIZE_MAX;
    for (uint32_t index = 0; index < count; index++) {
        size_t length = strlen(entries[index].name);
        if (used + length + 1u >= capacity) return SIZE_MAX;
        memcpy(into + used, entries[index].name, length);
        into[used + length] = '\n';
        used += length + 1u;
    }
    into[used] = '\0';
    return count;
}
