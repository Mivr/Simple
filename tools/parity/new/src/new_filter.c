#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/parity/new/src/new_internal.h"

enum {
    OLD_HEADER = 32,
    OLD_RECORD = 104,
    OLD_EVENT = 96,
    OLD_CORR_AT = 4,
    OLD_SEQ_AT = 8,
    OLD_FIRST_AT = 16,
    OLD_LOW_AT = 100,
    CHUNK_RECORDS = PARITY_NEW_MOVE_BYTES / OLD_RECORD,
    CHUNK_BYTES = CHUNK_RECORDS * OLD_RECORD
};

static const uint16_t dropped_kinds[] = {0x0B40};
static const char seed_name[] = "seed.dlog";

typedef struct {
    uint64_t old_seq;
    uint64_t new_seq;
    uint32_t run_old;
    uint32_t run_new;
    uint32_t dropped;
    bool intact;
} new_filter;

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = count; index > 0; index--) {
        value = (value << 8u) | bytes[index - 1u];
    }
    return value;
}

static void store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        bytes[index] = (unsigned char)(value >> (8u * index));
    }
}

static bool listed(uint16_t kind) {
    for (size_t index = 0; index < sizeof dropped_kinds / sizeof dropped_kinds[0]; index++) {
        if (dropped_kinds[index] == kind) {
            return true;
        }
    }
    return false;
}

static bool sealed(const unsigned char *record, uint64_t seq) {
    return load(record + OLD_EVENT, 4) == rawfile_crc32c(record, OLD_EVENT) && load(record + OLD_SEQ_AT, 8) == seq &&
           load(record + OLD_LOW_AT, 4) == (uint32_t)seq;
}

static void renumber(unsigned char *record, new_filter *filter) {
    uint32_t corr = (uint32_t)load(record + OLD_CORR_AT, 4);
    if (corr != 0 && corr == (uint32_t)filter->old_seq) {
        filter->run_old = corr;
        filter->run_new = (uint32_t)filter->new_seq;
    }
    if (corr != 0 && corr == filter->run_old) {
        store(record + OLD_CORR_AT, filter->run_new, 4);
    }
    store(record + OLD_SEQ_AT, filter->new_seq, 8);
    store(record + OLD_EVENT, rawfile_crc32c(record, OLD_EVENT), 4);
    store(record + OLD_LOW_AT, (uint32_t)filter->new_seq, 4);
}

static bool keep(unsigned char *record, new_filter *filter) {
    if (filter->intact && !sealed(record, filter->old_seq)) {
        filter->intact = false;
    }
    if (!filter->intact) {
        return true;
    }
    if (listed((uint16_t)load(record, 2))) {
        filter->old_seq++;
        filter->dropped++;
        return false;
    }
    renumber(record, filter);
    filter->old_seq++;
    filter->new_seq++;
    return true;
}

static size_t sift(unsigned char *chunk, size_t length, new_filter *filter) {
    size_t kept = 0;
    size_t whole = length - length % OLD_RECORD;
    for (size_t offset = 0; offset < whole; offset += OLD_RECORD) {
        if (keep(chunk + offset, filter)) {
            memmove(chunk + kept, chunk + offset, OLD_RECORD);
            kept += OLD_RECORD;
        }
    }
    memmove(chunk + kept, chunk + whole, length - whole);
    return kept + length - whole;
}

static ports_kfs_err_t copy_header(parity_new_runner *runner, ports_kfs_t from, core_str_t name, new_filter *filter) {
    ports_kfs_t into = runner->files;
    unsigned char *chunk = runner->seeder.chunk;
    size_t length = 0;
    ports_kfs_err_t result = from.ops->read_at(from.ctx, name, 0, chunk, OLD_HEADER, &length);
    if (result != PORTS_KFS_OK) {
        return result;
    }
    filter->old_seq = load(chunk + OLD_FIRST_AT, 8);
    filter->new_seq = filter->old_seq;
    filter->intact = length == OLD_HEADER;
    return into.ops->append_sync(into.ctx, new_seed_name(), chunk, length);
}

static ports_kfs_err_t copy_records(parity_new_runner *runner, ports_kfs_t from, core_str_t name, new_filter *filter) {
    ports_kfs_t into = runner->files;
    unsigned char *chunk = runner->seeder.chunk;
    uint64_t offset = OLD_HEADER;
    size_t length = 0;
    ports_kfs_err_t result;
    do {
        result = from.ops->read_at(from.ctx, name, offset, chunk, CHUNK_BYTES, &length);
        offset += length;
        if (result == PORTS_KFS_OK) {
            result = into.ops->append_sync(into.ctx, new_seed_name(), chunk, sift(chunk, length, filter));
        }
    } while (result == PORTS_KFS_OK && length == CHUNK_BYTES);
    return result;
}

core_str_t new_seed_name(void) {
    return (core_str_t){seed_name, sizeof seed_name - 1u};
}

bool new_filter_seed(parity_new_runner *runner, ports_kfs_t from, core_str_t name) {
    ports_kfs_t into = runner->files;
    new_filter filter;
    ports_kfs_err_t result = into.ops->remove(into.ctx, new_seed_name());
    memset(&filter, 0, sizeof filter);
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_NOT_FOUND) {
        return false;
    }
    result = copy_header(runner, from, name, &filter);
    if (result == PORTS_KFS_OK && filter.intact) {
        result = copy_records(runner, from, name, &filter);
    }
    runner->seeder.dropped = filter.dropped;
    return result == PORTS_KFS_OK;
}
