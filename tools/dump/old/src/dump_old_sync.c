#include "tools/dump/old/dump_old.h"

typedef struct sync_row {
    const char *name;
    uint8_t slice;
} sync_row;

static const sync_row rows[DUMP_OLD_SYNC_SLICES] = {
    {"sync.icash", CLUB_SLICE_ICASH},
    {"sync.d1", CLUB_SLICE_D1},
    {"sync.access", CLUB_SLICE_ACCESS},
    {"sync.viva", CLUB_SLICE_VIVA},
};

static bool all_zero(const unsigned char *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void print_row(dump_old_writer *writer, const sync_row *row) {
    size_t bytes = 0;
    const void *memory = dump_old_slice_any(writer, row->slice, &bytes);
    if (memory == NULL) return;
    if (!all_zero(memory, bytes)) {
        dump_old_fail(writer, DUMP_OLD_SYNC);
        return;
    }
    dump_old_begin(writer, row->name);
    dump_old_unsigned(writer, "initial", 1);
    dump_old_end(writer);
}

void dump_old_sync(dump_old_writer *writer) {
    for (size_t index = 0; index < DUMP_OLD_SYNC_SLICES; index++) print_row(writer, &rows[index]);
}
