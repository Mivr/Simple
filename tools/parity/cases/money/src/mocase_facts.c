#include <string.h>

#include "lib/rt/dlog/dlog.h"
#include "tools/parity/cases/money/mocase_walk.h"

static bool append_one(void *context, const ev_type_t *row, const void *payload, size_t size) {
    dlog_t *log = context;
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row, payload, size)) {
        return false;
    }
    event.h.seq = dlog_next_seq(log);
    return dlog_append(log, &event) == DLOG_OK;
}

static bool count_one(void *context, const ev_type_t *row, const void *payload, size_t size) {
    size_t *count = context;
    (void)row;
    (void)payload;
    (void)size;
    (*count)++;
    return true;
}

static bool keep_all(void *context, const ev_t *event) {
    (void)context;
    (void)event;
    return true;
}

bool mocase_facts_append(ports_kfs_t files, core_str_t name, mocase_facts_kind kind) {
    static _Alignas(8) unsigned char buffer[DLOG_REC_BYTES * 8];
    static dlog_t log;
    mocase_sink sink = {append_one, &log};
    uint64_t seen = 0;
    uint64_t torn = 0;
    if (dlog_open(&log, files, name, 1, buffer, sizeof buffer, keep_all, NULL, &seen, &torn) != DLOG_OK || torn != 0) {
        return false;
    }
    return mocase_walk(&sink, kind);
}

size_t mocase_facts_count(mocase_facts_kind kind) {
    size_t count = 0;
    mocase_sink sink = {count_one, &count};
    return mocase_walk(&sink, kind) ? count : 0;
}
