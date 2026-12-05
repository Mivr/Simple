#include <string.h>

#include "systems/outside/sync/sync_ask/tests/sync_ask_bench.h"

static _Alignas(16) unsigned char scratch_area[sizeof(sync_ask_scratch)];

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    ask_bench_book *book = out->host;
    uint32_t slot = book->commits;
    book->reserves++;
    if (slot >= ASK_BENCH_RECORDS || len > ASK_BENCH_RECORD_BYTES) return NULL;
    book->kinds[slot] = kind;
    book->lengths[slot] = len;
    return book->bytes[slot];
}

static void direct_commit(ev_out *out) {
    ask_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const ask_bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return scratch_area;
}

void ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    ev_view view = {.tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = SYNC_CALL_ASKED, .seq = 1, .time_us = 1};
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    book->scratch_bytes = scene->scratch_bytes;
    sync_ask_module.handlers[0].handle(&view, &head, payload, &out);
}

bool ask_bench_book_broken(const ask_bench_book *book, const call_request *call) {
    sync_answered answered;
    uint32_t text_bytes = (uint32_t)strlen(ask_bench_internal_failure);
    if (book->commits != 1u || book->kinds[0] != SYNC_ANSWERED) return false;
    if (book->lengths[0] != SYNC_ANSWERED_BYTES + text_bytes) return false;
    memcpy(&answered, book->bytes[0], sizeof answered);
    if (memcmp(&answered.call, call, sizeof *call) != 0 || answered.text_bytes != text_bytes) return false;
    if (answered.outcome != SYNC_OUTCOME_BAD_ARGUMENTS || answered.systems != 0u || answered.reserved != 0u) return false;
    return memcmp(book->bytes[0] + SYNC_ANSWERED_BYTES, ask_bench_internal_failure, text_bytes) == 0;
}
