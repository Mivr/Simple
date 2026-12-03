#include <string.h>

#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    members_bench_book *book = out->host;
    (void)kind;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    members_bench_book *book = out->host;
    book->commits++;
}

void members_bench_direct(const counts_members_book *book, const void *tail, uint32_t tail_bytes, members_bench_book *out) {
    ev_view_read read = {.state = book, .bytes = sizeof *book};
    ev_view view = {.reads = &read, .read_count = 1, .tail = tail, .tail_bytes = tail_bytes};
    ev_out sink = {.reserve = direct_reserve, .commit = direct_commit, .host = out};
    caller_ask ask = {.conn = members_bench_conn(), .email_bytes = 7, .name_bytes = 3};
    unsigned char payload[CALLER_ASK_BYTES];
    ev_head head = {.len = CALLER_ASK_BYTES, .kind = COUNTS_CALLER_ASK, .seq = 1, .time_us = 1};
    memcpy(payload, &ask, sizeof payload);
    memset(out, 0, sizeof *out);
    counts_members_module.handlers[0].handle(&view, &head, payload, &sink);
}
