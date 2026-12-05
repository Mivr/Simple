#include "lib/mod/http/tests/http_direct.h"

#include <string.h>

#include "lib/rt/evcontract/evcontract.h"

static _Alignas(16) unsigned char direct_scratch[sizeof(http_route_scratch) + 64];
static _Alignas(8) unsigned char direct_payload[HTTP_RECEIVED_BYTES];

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    http_direct_book *book = out->host;
    book->reserves++;
    if (book->refuse || len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    memset(book->bytes, 0, sizeof book->bytes);
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    http_direct_book *book = out->host;
    book->commits++;
}

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    http_direct_book *book = out->host;
    book->scratches++;
    *bytes = 0;
    if (book->no_scratch) return NULL;
    memset(direct_scratch, 0, sizeof direct_scratch);
    *bytes = book->scratch_bytes;
    return direct_scratch;
}

void http_direct_run(const http_direct_scene *scene, uint32_t handler, const void *event, http_direct_book *book) {
    static const declare_table owed_nothing;
    ev_view_read reads[2] = {{.state = scene->table, .bytes = scene->read_bytes},
                             {.state = scene->front != NULL ? scene->front : &owed_nothing, .bytes = sizeof(declare_table)}};
    ev_view view = {.reads = reads, .read_count = scene->table == NULL ? 0 : 2, .tail = scene->tail,
                    .tail_bytes = scene->tail_bytes, .system = 3, .base = 4096};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch_of, .host = book};
    uint32_t fixed = handler == HTTP_DIRECT_RECEIVED ? HTTP_RECEIVED_BYTES : HTTP_REFUSED_BYTES;
    ev_head head = {.len = fixed + scene->tail_bytes, .kind = 0, .seq = 1, .time_us = scene->time_us};
    memset(direct_payload, 0, sizeof direct_payload);
    memcpy(direct_payload, event, fixed);
    http_module.handlers[handler].handle(&view, &head, direct_payload, &out);
}

bool http_direct_sent(const http_direct_book *book, uint64_t conn, const char *bytes) {
    size_t length = strlen(bytes);
    http_send send;
    if (book->reserves != 1 || book->commits != 1 || length > sizeof book->bytes - HTTP_SEND_BYTES) return false;
    if (book->reserved_bytes != HTTP_SEND_BYTES + length) return false;
    memset(&send, 0, sizeof send);
    send.conn = conn;
    send.total = (uint32_t)length;
    send.bytes = (uint32_t)length;
    send.last = 1;
    return memcmp(book->bytes, &send, sizeof send) == 0 && memcmp(book->bytes + sizeof send, bytes, length) == 0;
}
