#include <string.h>

#include "tools/lake/print/lakeprint.h"
#include "tools/parity/cases/sync/sycase_scan.h"

static _Alignas(8) unsigned char lake_memory[LAKEPRINT_MAX_MEMORY_BYTES];
static lakeprint_marks lake_marks;

static void start(sycase_scan *scan, uint32_t services, parity_outside_spelling spelling) {
    scan->services = services;
    scan->spelling = spelling;
    scan->found = false;
    scan->which = 0;
    scan->kept = 0;
}

static void look(sycase_scan *scan) {
    core_str_t text = {scan->window, scan->kept};
    if (!scan->found && parity_outside_canary_in(text, scan->services, scan->spelling, &scan->which)) scan->found = true;
    if (scan->kept <= SYCASE_SCAN_OVERLAP) return;
    memmove(scan->window, scan->window + scan->kept - SYCASE_SCAN_OVERLAP, SYCASE_SCAN_OVERLAP);
    scan->kept = SYCASE_SCAN_OVERLAP;
}

static bool take(void *context, const char *text, size_t length) {
    sycase_scan *scan = context;
    while (length > 0) {
        size_t room = sizeof scan->window - scan->kept;
        size_t part = length < room ? length : room;
        memcpy(scan->window + scan->kept, text, part);
        scan->kept += part;
        text += part;
        length -= part;
        if (scan->kept == sizeof scan->window) look(scan);
    }
    return true;
}

static sycase_scan_rc verdict(sycase_scan *scan) {
    look(scan);
    return scan->found ? SYCASE_SCAN_FOUND : SYCASE_SCAN_CLEAN;
}

sycase_scan_rc sycase_scan_raw(sycase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services) {
    uint64_t offset = 0;
    size_t count = 1;
    start(scan, services, PARITY_OUTSIDE_BYTES);
    while (count > 0) {
        size_t room = sizeof scan->window - scan->kept;
        if (files.ops->read_at(files.ctx, name, offset, scan->window + scan->kept, room, &count) != PORTS_KFS_OK) {
            return SYCASE_SCAN_UNREADABLE;
        }
        scan->kept += count;
        offset += count;
        if (scan->kept == sizeof scan->window) look(scan);
    }
    return verdict(scan);
}

sycase_scan_rc sycase_scan_lake(sycase_scan *scan, ports_kfs_t files, core_str_t name, uint32_t services) {
    lakeprint_args args = {files, name, take, scan, lake_memory, sizeof lake_memory};
    start(scan, services, PARITY_OUTSIDE_HEX);
    if (!lakeprint_marks_read(&lake_marks, "", 0)) return SYCASE_SCAN_UNREADABLE;
    if (lakeprint_run(&args, &lake_marks) != LAKEPRINT_OK) return SYCASE_SCAN_UNREADABLE;
    return verdict(scan);
}
