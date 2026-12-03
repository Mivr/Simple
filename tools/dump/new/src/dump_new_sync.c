#include "tools/dump/new/dump_new.h"

static const char *const rows[DUMP_NEW_SYNC_ROWS] = {"sync.icash", "sync.d1", "sync.access", "sync.viva"};

void dump_new_sync(dump_new_writer *writer) {
    for (size_t index = 0; index < DUMP_NEW_SYNC_ROWS; index++) {
        dump_new_begin(writer, rows[index]);
        dump_new_unsigned(writer, "initial", 1);
        dump_new_end(writer);
    }
}
