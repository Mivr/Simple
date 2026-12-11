#include <string.h>

#include "tools/lake/print/lakeprint.h"
#include "tools/parity/cases/viva/vvcase_idle.h"

static _Alignas(8) unsigned char lake_memory[LAKEPRINT_MAX_MEMORY_BYTES];
static lakeprint_marks lake_marks;
static const char digits[] = "0123456789";

static void count_byte(vvcase_idle_count *count, char byte) {
    const char *digit = byte == '\0' ? NULL : strchr(digits, byte);
    if (byte == '\n') {
        count->line_start = true;
        return;
    }
    if (count->line_start) {
        count->line_start = false;
        count->in_system = true;
        count->system = 0;
        count->records++;
    }
    if (!count->in_system) return;
    if (digit != NULL && count->system < UINT32_MAX / 16u) {
        count->system = count->system * 10u + (uint32_t)(digit - digits);
        return;
    }
    count->in_system = false;
    if (count->system == VVCASE_IDLE_OUTSIDE) count->outside_records++;
}

static bool take(void *context, const char *text, size_t length) {
    vvcase_idle_count *count = context;
    for (size_t index = 0; index < length; index++) count_byte(count, text[index]);
    return true;
}

static bool count_rows(vvcase_idle_work *work, vvcase_idle_figure *figure) {
    lakeprint_args args = {simfs_port(&work->run.files), parity_new_file_name(), take, &work->count, lake_memory,
                           sizeof lake_memory};
    memset(&work->count, 0, sizeof work->count);
    work->count.line_start = true;
    if (!lakeprint_marks_read(&lake_marks, "", 0) || lakeprint_run(&args, &lake_marks) != LAKEPRINT_OK) return false;
    figure->records = work->count.records;
    figure->outside_records = work->count.outside_records;
    return true;
}

static uint64_t lines_of(core_str_t text) {
    uint64_t lines = 0;
    for (size_t index = 0; index < text.len; index++) lines += text.ptr[index] == '\n' ? 1u : 0u;
    return lines;
}

vvcase_new_rc vvcase_idle_measure(vvcase_idle_work *work, const vvcase_def *def, vvcase_idle_figure *figure) {
    vvcase_new_rc result;
    if (work == NULL || def == NULL || figure == NULL) return VVCASE_NEW_ARG;
    memset(figure, 0, sizeof *figure);
    work->run.store = work->store;
    work->run.store_bytes = sizeof work->store;
    work->run.disk_bytes = parity_new_disk_bytes() + (size_t)VVCASE_IDLE_ROOM;
    result = vvcase_new_run(&work->run, def);
    if (result != VVCASE_NEW_OK) return result;
    figure->file_bytes = vvcase_new_file_bytes(&work->run);
    figure->exchanges = lines_of(core_buf_str(&work->run.exchanges));
    figure->raw = vvcase_new_scan(&work->run, false);
    figure->lake = vvcase_new_scan(&work->run, true);
    return count_rows(work, figure) ? VVCASE_NEW_OK : VVCASE_NEW_DUMP;
}
