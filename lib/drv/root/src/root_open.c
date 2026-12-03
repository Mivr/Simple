#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"

enum { CUT_OFFSET_AT = 16, CUT_OFFSET_BYTES = 8, BYTE_BITS = 8 };

static const char CUT_NAME[] = "events.raw.cut";

static int poisoned(root_job *job) {
    core_buf_t line;
    root_line_open(job, &line);
    root_line_put(&line, "the event file is poisoned; reboot or verify it, then run ");
    root_line_put(&line, job->config->program);
    root_line_put(&line, " unpoison");
    root_line_say(job, &line, true);
    return ROOT_EXIT_FAILED;
}

static int open_failed(root_job *job, evhost_rc result) {
    if (result == EVHOST_POISONED) return poisoned(job);
    if (result == EVHOST_LOCKED) {
        return root_fail_on(job, "another server is already running on ", core_str_from_cstr(job->memory->lock_key));
    }
    if (result == EVHOST_UNSAVED) {
        return root_fail(job, "cannot save the torn end of events.raw to events.raw.cut (the side file could not be "
                              "written or is at its limit); nothing cut; not starting");
    }
    return root_fail_on(job, "cannot open the event file: ", core_str_from_cstr(root_host_rc_name(result)));
}

static bool cut_offset(root_job *job, uint64_t *offset) {
    ports_kfs_t data = job->memory->data;
    unsigned char bytes[CUT_OFFSET_BYTES];
    size_t read = 0;
    uint64_t record_at = job->memory->report.saved_at;
    *offset = 0;
    if (record_at > UINT64_MAX - CUT_OFFSET_AT) return false;
    if (data.ops->read_at(data.ctx, core_str_from_cstr(CUT_NAME), record_at + CUT_OFFSET_AT, bytes, sizeof bytes, &read) !=
            PORTS_KFS_OK || read != sizeof bytes) {
        return false;
    }
    for (uint32_t index = CUT_OFFSET_BYTES; index > 0; index--) *offset = *offset << BYTE_BITS | bytes[index - 1u];
    return true;
}

static void say_cut(root_job *job) {
    const evhost_report *report = &job->memory->report;
    uint64_t offset = 0;
    bool known = cut_offset(job, &offset);
    core_buf_t line;
    root_line_open(job, &line);
    root_line_put(&line, "cut ");
    core_buf_put_u64(&line, report->torn_bytes);
    root_line_put(&line, " bytes from the end of events.raw at offset ");
    if (known) core_buf_put_u64(&line, offset);
    if (!known) root_line_put(&line, "unknown");
    root_line_put(&line, "; saved in events.raw.cut at ");
    core_buf_put_u64(&line, report->saved_at);
    root_line_say(job, &line, true);
}

int root_open(root_job *job) {
    root_memory *memory = job->memory;
    evhost_rc result;
    if (memory->wiring.store_count > 0) evhost_set_blobs(&memory->host, blobs_window, &memory->stores);
    result = evhost_open(&memory->host, &memory->hosting, &memory->report);
    if (result != EVHOST_OK) return open_failed(job, result);
    if (memory->report.saved && memory->report.torn_bytes > 0) say_cut(job);
    return ROOT_GOING;
}
