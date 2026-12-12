#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/declare/src/declare_glue.h"

typedef struct declare_work {
    const declare_table *table;
    const declare_progress *progress;
    ev_out *out;
    declare_scratch *scratch;
    uint32_t missed;
    uint32_t sent;
    bool starting;
    bool failed;
} declare_work;

static bool work_open(declare_work *work, const ev_view *view, ev_out *out) {
    uint32_t bytes = 0;
    memset(work, 0, sizeof *work);
    work->out = out;
    work->table = declare_read_table(view);
    work->progress = declare_read_progress(view);
    work->scratch = ev_scratch(out, &bytes);
    if (work->table == NULL || work->progress == NULL || work->scratch == NULL) return false;
    return bytes >= sizeof(declare_scratch) && declare_own_valid(work->progress->own);
}

static bool owed(const declare_work *work, const declare_wait *wait) {
    if (work->starting || wait->current == 0u) return true;
    if (wait->seen != 0u) return false;
    if (wait->refused != 0u) return true;
    return wait->fresh == 0u && (uint64_t)wait->left_s <= 1u + (uint64_t)work->missed;
}

static bool emit_row(declare_work *work, declare_ref ref, uint32_t bytes, const unsigned char *hash) {
    declare_row event;
    unsigned char *tail = NULL;
    memset(&event, 0, sizeof event);
    event.address = work->progress->own;
    event.row_kind = ref.row_kind;
    event.row = ref.row;
    event.wire_bytes = bytes;
    memcpy(event.hash, hash, DECLARE_HASH_BYTES);
    tail = declare_emit_row(work->out, &event, bytes);
    if (tail == NULL) return false;
    memcpy(tail, work->scratch->wire, bytes);
    ev_commit(work->out);
    work->sent++;
    return true;
}

static void consider(declare_work *work, declare_ref ref) {
    const declare_wait *wait = &work->progress->rows[declare_place_of(ref.row_kind, ref.row)];
    unsigned char hash[DECLARE_HASH_BYTES];
    uint32_t bytes = 0;
    if (wait->accepted == 0u && !owed(work, wait)) return;
    bytes = declare_wire_write(work->table, ref, work->scratch->wire, DECLARE_WIRE_MAX);
    if (bytes == 0u) return;
    declare_wire_hash(work->scratch->wire, bytes, hash);
    if (wait->accepted == 1u && memcmp(hash, wait->hash, DECLARE_HASH_BYTES) == 0) return;
    work->failed = !emit_row(work, ref, bytes, hash);
}

static bool going(const declare_work *work) {
    return !work->failed && work->sent < DECLARE_SEND_MAX;
}

static void scan(declare_work *work) {
    const uint8_t order[] = {DECLARE_ENDPOINT, DECLARE_SERVER, DECLARE_TOOL, DECLARE_FAMILY, DECLARE_ACTION};
    for (uint32_t nth = 0; nth < sizeof order; nth++) {
        uint8_t kind = order[nth];
        uint32_t count = declare_rows_of(work->table, kind);
        for (uint32_t row = 0; row < count && going(work); row++) {
            consider(work, (declare_ref){.row_kind = kind, .reserved = 0, .row = (uint16_t)row});
        }
    }
}

static clockwake_need need_after(const declare_work *work, declare_fold_mode fold) {
    declare_need_scan scan = {.table = work->table, .progress = work->progress, .wire = work->scratch->wire,
                              .missed = work->missed, .fold = fold, .hashes_checked = true};
    clockwake_need need = {.seconds = 1, .data_time = false};
    if (work->sent == 0u) need.seconds = declare_need(&scan);
    return need;
}

void declare_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    declare_work work;
    (void)head;
    if (!work_open(&work, view, out)) return;
    work.missed = event->missed;
    scan(&work);
    (void)clockwake_after_tick(out, DECLARE_SLOT_WAKE, need_after(&work, DECLARE_FOLD_TICK), event);
}

void declare_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    declare_work work;
    (void)head;
    (void)event;
    if (!work_open(&work, view, out)) return;
    work.starting = true;
    scan(&work);
    (void)clockwake_after_start(out, DECLARE_SLOT_WAKE, need_after(&work, DECLARE_FOLD_START));
}

void declare_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const declare_progress *progress = declare_read_progress(view);
    clockwake_need need = {.seconds = 1, .data_time = false};
    if (progress == NULL || head->cause != 0u || event->origin_seq == 0u) return;
    for (uint32_t place = 0; place < DECLARE_PLACES; place++) {
        if (!declare_refusal_hits(&progress->rows[place], event->origin_seq)) continue;
        (void)clockwake_after_step(out, DECLARE_SLOT_WAKE, need, progress->wake_s);
        return;
    }
}
