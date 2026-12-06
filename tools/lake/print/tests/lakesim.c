#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tools/lake/print/tests/lakesim.h"

enum { LAKESIM_FILES = 8, LAKESIM_DATA_CAP = 4 * 1024 * 1024, LAKESIM_STORE_BYTES = LAKESIM_DATA_CAP + 65536 };

static _Alignas(16) unsigned char lakesim_store[LAKESIM_STORE_BYTES];
static _Alignas(8) unsigned char lakesim_memory[LAKEKIT_MEMORY_BYTES];
static simfs_t lakesim_files;
static lakeprint_marks lakesim_current;
static char lakesim_out[LAKESIM_OUTPUT_BYTES];
static char lakesim_expected[LAKESIM_OUTPUT_BYTES];
static size_t lakesim_out_length;
static size_t lakesim_expected_length;
static size_t lakesim_out_limit = LAKESIM_OUTPUT_BYTES;

static ports_kfs_t lakesim_port(void) {
    return simfs_port(&lakesim_files);
}

bool lakesim_start(void) {
    if (simfs_storage_bytes(LAKESIM_FILES, LAKESIM_DATA_CAP) > sizeof lakesim_store) return false;
    if (!simfs_init(&lakesim_files, lakesim_store, sizeof lakesim_store, LAKESIM_FILES, LAKESIM_DATA_CAP)) return false;
    memset(&lakesim_current, 0, sizeof lakesim_current);
    lakesim_out_limit = LAKESIM_OUTPUT_BYTES;
    lakesim_expect_reset();
    return lakekit_open(lakesim_port(), lakesim_name(), 1);
}

bool lakesim_reopen(uint64_t seed) {
    return lakekit_open(lakesim_port(), lakesim_name(), seed);
}

simfs_t *lakesim_fs(void) {
    return &lakesim_files;
}

core_str_t lakesim_name(void) {
    return core_str_from_cstr("events");
}

bool lakesim_use_marks(const char *text) {
    return lakeprint_marks_read(&lakesim_current, text, strlen(text));
}

lakeprint_marks *lakesim_marks(void) {
    return &lakesim_current;
}

static bool capture(void *context, const char *text, size_t length) {
    (void)context;
    if (length > lakesim_out_limit - lakesim_out_length) return false;
    memcpy(lakesim_out + lakesim_out_length, text, length);
    lakesim_out_length += length;
    return true;
}

lakeprint_args lakesim_args(void) {
    lakeprint_args args;
    memset(&args, 0, sizeof args);
    args.files = lakesim_port();
    args.name = lakesim_name();
    args.write = capture;
    args.memory = lakesim_memory;
    args.memory_bytes = sizeof lakesim_memory;
    return args;
}

lakeprint_rc lakesim_print_with(const lakeprint_args *args) {
    lakesim_out_length = 0;
    return lakeprint_run(args, &lakesim_current);
}

lakeprint_rc lakesim_print(void) {
    lakeprint_args args = lakesim_args();
    return lakesim_print_with(&args);
}

void lakesim_fail_output_after(size_t bytes) {
    lakesim_out_limit = bytes;
}

const char *lakesim_output(void) {
    return lakesim_out;
}

size_t lakesim_output_length(void) {
    return lakesim_out_length;
}

void lakesim_expect_reset(void) {
    lakesim_expected_length = 0;
}

static bool expect_text(const char *text) {
    size_t length = strlen(text);
    if (length > sizeof lakesim_expected - lakesim_expected_length) return false;
    memcpy(lakesim_expected + lakesim_expected_length, text, length);
    lakesim_expected_length += length;
    return true;
}

static bool expect_hex(const lakekit_spec *owner, uint32_t len) {
    static const char digits[] = "0123456789abcdef";
    char pair[3] = {0, 0, 0};
    uint32_t index;
    unsigned char value;
    for (index = 0; index < len; index++) {
        value = lakekit_payload_byte(owner->system, owner->seq, index);
        pair[0] = digits[value >> 4];
        pair[1] = digits[value & 0x0Fu];
        if (!expect_text(pair)) return false;
    }
    return expect_text("\n");
}

bool lakesim_expect_row(const lakekit_spec *row, const lakekit_spec *origin) {
    char fields[256];
    const lakekit_spec *owner = origin == NULL ? row : origin;
    int written = snprintf(fields, sizeof fields, "%u\t%u\t%" PRIu64 "\t0\t%" PRId64 "\t%d\t%u\t%" PRIu64 "\t",
                           (unsigned)row->system, (unsigned)row->kind, row->seq, owner->time_us, origin == NULL ? 0 : 1,
                           origin == NULL ? 0u : (unsigned)origin->system, origin == NULL ? (uint64_t)0 : origin->seq);
    if (written < 0 || (size_t)written >= sizeof fields || !expect_text(fields)) return false;
    return expect_hex(owner, owner->len);
}

uint32_t lakesim_crc_at(uint64_t offset) {
    unsigned char crc[4];
    size_t got = 0;
    ports_kfs_t port = lakesim_port();
    if (port.ops->read_at(port.ctx, lakesim_name(), offset, crc, sizeof crc, &got) != PORTS_KFS_OK || got != 4) return 0;
    return (uint32_t)crc[0] | ((uint32_t)crc[1] << 8) | ((uint32_t)crc[2] << 16) | ((uint32_t)crc[3] << 24);
}

bool lakesim_expect_marks(uint64_t group_end, uint64_t group_number) {
    char line[128];
    uint64_t commit_at = group_end - RAWFILE_COMMIT_BYTES;
    int written = snprintf(line, sizeof line, "lakemarks 1\ncommit %" PRIu64 " %" PRIu64 " %" PRIu32 "\n", commit_at,
                           group_number, lakesim_crc_at(commit_at));
    return written > 0 && (size_t)written < sizeof line && expect_text(line);
}

bool lakesim_expect_system(uint16_t system, uint64_t seq) {
    char line[64];
    int written = snprintf(line, sizeof line, "system %u %" PRIu64 "\n", (unsigned)system, seq);
    return written > 0 && (size_t)written < sizeof line && expect_text(line);
}

bool lakesim_output_is_expected(void) {
    if (lakesim_out_length != lakesim_expected_length) return false;
    return memcmp(lakesim_out, lakesim_expected, lakesim_out_length) == 0;
}

bool lakesim_printed(const lakesim_view *view) {
    uint32_t index;
    lakesim_expect_reset();
    for (index = 0; index < view->count; index++) {
        if (!lakesim_expect_row(&view->rows[index].row, view->rows[index].origin)) return false;
    }
    if (view->group_end > 0 && !lakesim_expect_marks(view->group_end, view->group_number)) return false;
    for (index = 0; index < view->systems; index++) {
        if (!lakesim_expect_system((uint16_t)(index + 1u), view->seqs[index])) return false;
    }
    return lakesim_output_is_expected();
}

bool lakesim_exists(const char *name) {
    size_t size = 0;
    ports_kfs_t port = lakesim_port();
    ports_kfs_err_t found = port.ops->read_all(port.ctx, core_str_from_cstr(name), NULL, 0, &size);
    return found != PORTS_KFS_E_NOT_FOUND;
}

bool lakesim_remove(void) {
    ports_kfs_t port = lakesim_port();
    return port.ops->remove(port.ctx, lakesim_name()) == PORTS_KFS_OK;
}

bool lakesim_file_bytes(unsigned char *into, size_t cap, size_t *length) {
    ports_kfs_t port = lakesim_port();
    return port.ops->read_all(port.ctx, lakesim_name(), into, cap, length) == PORTS_KFS_OK;
}
