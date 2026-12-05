#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

static const char *const op_keys[RECEIPTS_OP_KEYS] = {
    "OperationID",         "OperationStatus",          "OperationType",           "OperationCompleteDate",
    "OperationPosCompleteDate", "OperationCreateDate", "OperationCashRegisterID", "OperationPayedSum",
};

static const receipts_fields op_fields = {op_keys, RECEIPTS_OP_KEYS, icash_parse_receipts_op_field};

static bool lists_ids(uint16_t operation) {
    return operation == ICASH_OP_COMPLETED || operation == ICASH_OP_OPEN;
}

static bool puts_receipts(uint16_t operation) {
    return operation == ICASH_OP_DELETED || operation == ICASH_OP_OPEN;
}

static uint8_t wanted_status(uint16_t operation) {
    if (operation == ICASH_OP_COMPLETED) return RECEIPTS_ROW_NORMAL;
    if (operation == ICASH_OP_DELETED) return RECEIPTS_ROW_DELETED;
    return RECEIPTS_ROW_POS_OPEN;
}

static bool timed(const receipts_run *run) {
    const receipts_op_row *row = &run->row.base;
    if (run->operation == ICASH_OP_COMPLETED) return row->complete_ok;
    if (run->operation == ICASH_OP_DELETED) return row->complete_ok || row->create_ok;
    return row->create_ok;
}

static bool usable(const receipts_run *run, bool repeated) {
    const receipts_op_row *row = &run->row.base;
    if (repeated || row->bad || !row->receipt_ok || row->status != wanted_status(run->operation)) return false;
    return icash_parse_receipts_kind_ok(row) && timed(run);
}

static bool fits(const receipts_run *run) {
    uint32_t puts = puts_receipts(run->operation) ? 1u : 0u;
    uint32_t listed = 0;
    if (lists_ids(run->operation)) listed = run->chunk.count >= ICASH_LISTED_IDS ? 2u : 1u;
    return icash_parse_receipts_room(run, puts, listed);
}

static void note_order(receipts_chunk *chunk, uint32_t receipt) {
    if (chunk->unsorted || receipt <= chunk->last) chunk->unsorted = true;
}

static bool put_receipt(receipts_run *run) {
    const receipts_op_row *row = &run->row.base;
    bool open = run->operation == ICASH_OP_OPEN;
    int64_t night_utc = open || !row->complete_ok ? row->create_utc : row->complete_utc;
    money_sales_receipt receipt;
    memset(&receipt, 0, sizeof receipt);
    receipt.receipt = row->receipt;
    receipt.night = icash_parse_receipts_night(night_utc);
    receipt.other_cents = open ? icash_parse_receipts_clamp(row->payed_cents) : 0;
    receipt.reg = icash_parse_receipts_register_of(run->tills, row);
    receipt.status = open ? MONEY_RECEIPT_OPEN : MONEY_RECEIPT_VOID;
    receipt.kind = row->kind;
    if (!icash_parse_receipts_issue(run, RECEIPTS_KIND_PUT_RECEIPT, &receipt)) return false;
    if (run->done.put < UINT32_MAX) run->done.put++;
    return true;
}

static uint8_t skip_row(receipts_run *run) {
    const receipts_op_row *row = &run->row.base;
    if (row->receipt_ok) run->last_read = row->receipt;
    if (run->done.skipped < UINT32_MAX) run->done.skipped++;
    return RECEIPTS_ROW_GO_ON;
}

static uint8_t stop_row(receipts_run *run) {
    if (run->operation == ICASH_OP_OPEN) note_order(&run->chunk, run->row.base.receipt);
    return RECEIPTS_ROW_STOP;
}

uint8_t icash_parse_receipts_listing_row(receipts_run *run, bool repeated) {
    const receipts_op_row *row = &run->row.base;
    if (!usable(run, repeated)) return skip_row(run);
    if (!fits(run)) return stop_row(run);
    run->last_read = row->receipt;
    if (run->operation == ICASH_OP_COMPLETED && row->complete_utc > run->newest_utc) run->newest_utc = row->complete_utc;
    if (puts_receipts(run->operation) && !put_receipt(run)) return RECEIPTS_ROW_FAIL;
    if (lists_ids(run->operation) && !icash_parse_receipts_chunk_add(run, row->receipt)) return RECEIPTS_ROW_FAIL;
    return RECEIPTS_ROW_GO_ON;
}

bool icash_parse_receipts_chunk_flush(receipts_run *run, bool end) {
    receipts_chunk *chunk = &run->chunk;
    icash_listed listed;
    memset(&listed, 0, sizeof listed);
    listed.listing = chunk->listing;
    listed.count = chunk->count;
    memcpy(listed.ids, chunk->ids, sizeof listed.ids);
    if (chunk->listing == ICASH_LISTING_OPEN) {
        listed.prev_id = chunk->prev;
        listed.flags = (uint8_t)((end ? ICASH_LISTED_END : 0) | (chunk->unsorted ? ICASH_LISTED_UNSORTED : 0));
    }
    if (chunk->count > 0) chunk->prev = chunk->ids[chunk->count - 1u];
    chunk->count = 0;
    memset(chunk->ids, 0, sizeof chunk->ids);
    return icash_parse_receipts_issue(run, RECEIPTS_KIND_LISTED, &listed);
}

bool icash_parse_receipts_chunk_add(receipts_run *run, uint32_t receipt) {
    receipts_chunk *chunk = &run->chunk;
    note_order(chunk, receipt);
    chunk->last = receipt;
    if (chunk->count >= ICASH_LISTED_IDS && !icash_parse_receipts_chunk_flush(run, false)) return false;
    chunk->ids[chunk->count++] = receipt;
    return true;
}

static uint32_t carried_commands(const receipts_run *run) {
    const icash_done *done = &run->done;
    uint64_t ids = 0, total;
    if (run->operation == ICASH_OP_COMPLETED && done->rows >= done->skipped) ids = done->rows - done->skipped;
    if (run->operation == ICASH_OP_OPEN) ids = done->put;
    total = (uint64_t)done->put + ids / ICASH_LISTED_IDS;
    if (run->operation == ICASH_OP_COMPLETED && run->arg.mark_utc > 0) total++;
    return total > UINT32_MAX ? UINT32_MAX : (uint32_t)total;
}

static void listing_open(receipts_run *run) {
    receipts_chunk *chunk = &run->chunk;
    bool open = run->operation == ICASH_OP_OPEN;
    uint8_t unsorted = run->resumed ? (uint8_t)(run->done.flags & ICASH_DONE_UNSORTED) : (uint8_t)(run->arg.flags & ICASH_ARG_UNSORTED);
    memset(chunk, 0, sizeof *chunk);
    chunk->listing = (uint8_t)(open ? ICASH_LISTING_OPEN : run->operation == ICASH_OP_COMPLETED ? ICASH_LISTING_COMPLETED : 0);
    chunk->prev = run->done.last_id;
    chunk->last = run->done.last_id;
    chunk->unsorted = open && unsorted != 0;
    run->last_read = run->done.last_id;
    run->newest_utc = run->done.newest_utc;
    if (run->resumed) run->commands = carried_commands(run);
}

static bool last_page(const receipts_run *run) {
    if (run->done.rows < ICASH_PARSE_RECEIPTS_PAGE_ROWS) return true;
    return run->total_ok && (uint64_t)run->arg.offset + run->done.rows >= run->done.total;
}

static bool flush_needed(const receipts_run *run, bool end) {
    if (run->chunk.listing == 0) return false;
    return run->chunk.count > 0 || (end && run->chunk.listing == ICASH_LISTING_OPEN);
}

static uint8_t listing_close(receipts_run *run, bool end) {
    bool open = run->operation == ICASH_OP_OPEN;
    run->done.last_id = open ? run->chunk.last : run->last_read;
    run->done.newest_utc = run->newest_utc;
    run->done.flags = (uint8_t)(open && run->chunk.unsorted ? ICASH_DONE_UNSORTED : 0);
    if (end) run->done.flags |= ICASH_DONE_END;
    if (flush_needed(run, end) && !icash_parse_receipts_chunk_flush(run, end)) return RECEIPTS_SLICE_MALFORMED;
    return run->stopped ? RECEIPTS_SLICE_MORE : RECEIPTS_SLICE_DONE;
}

static bool mark_first(receipts_run *run) {
    money_sales_mark mark;
    if (run->resumed || run->operation != ICASH_OP_COMPLETED || run->arg.mark_utc <= 0) return true;
    memset(&mark, 0, sizeof mark);
    mark.up_to_utc = run->arg.mark_utc;
    return icash_parse_receipts_issue(run, RECEIPTS_KIND_TAKEN_UP_TO, &mark);
}

uint8_t icash_parse_receipts_listing(receipts_run *run) {
    listing_open(run);
    if (!mark_first(run) || !icash_parse_receipts_walk_rows(run, &op_fields)) return RECEIPTS_SLICE_MALFORMED;
    return listing_close(run, !run->stopped && last_page(run));
}
