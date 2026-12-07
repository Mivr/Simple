#include "systems/demo_tally/counts/counts_view/tests/counts_view_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 65536, SENT_BYTES = COUNTS_ANSWERED_BYTES + VIEW_BENCH_TEXT_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX];
static evtest_kit kit;

static const ev_instance instances[] = {{.module = &counts_view_module}};

static const ev_subsystem subsystem = {.name = "counts", .catalog = &counts_catalog, .instances = instances,
                                       .instance_count = 1};

bool counts_view_bench_open(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &subsystem, .module = "counts.view",
                            .area = area, .area_bytes = sizeof area, .system_number = 2};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *counts_view_bench_get(void) {
    return &kit.bench;
}

counts_answered counts_view_bench_answered(uint8_t outcome, uint32_t counter, int64_t total, int32_t amount) {
    counts_answered answered = {.call = {.ticket = {.conn = 0x1122334455667788u, .person = 0x01020304u,
                                                    .tool = 1, .caller = CALL_CALLER_READER},
                                         .starts = 0x0102030405060708u, .address = {.system = 2, .slot = 1}},
                                .total = total, .counter = counter, .amount = amount, .outcome = outcome};
    return answered;
}

evtest_rc counts_view_bench_deliver(const counts_answered *answered, const char *text, bool stored) {
    uint32_t length = (uint32_t)strlen(text);
    counts_answered fixed = *answered;
    evtest_event event = {.kind = COUNTS_ANSWERED, .len = COUNTS_ANSWERED_BYTES + length, .payload = sent,
                          .time_us = 1000, .stored = stored};
    fixed.text_bytes = (uint16_t)length;
    memset(sent, 0, sizeof sent);
    memcpy(sent, &fixed, sizeof fixed);
    memcpy(sent + sizeof fixed, text, length);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc view_bench_deliver_stored(const unsigned char *payload, uint32_t bytes) {
    evtest_event event = {.kind = COUNTS_ANSWERED, .len = bytes, .payload = payload, .time_us = 1000, .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

static bool rendered_is(const unsigned char *tail, uint32_t bytes, core_str_t text) {
    core_buf_t buffer;
    core_str_t shown;
    if (!core_buf_init(&buffer, rendered, sizeof rendered)) return false;
    if (rows_render(tail, bytes, &buffer) != ROWS_RENDERED) return false;
    shown = core_buf_str(&buffer);
    return shown.len == text.len && (text.len == 0u || memcmp(shown.ptr, text.ptr, shown.len) == 0);
}

bool counts_view_bench_payload_sized(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply,
                              core_str_t text) {
    call_reply fixed;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != reply->conn || fixed.is_error != (reply->is_error ? 1u : 0u) || fixed.overflow != 0u) return false;
    if (fixed.rows != 1u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    return rendered_is(payload + CALL_REPLY_BYTES, fixed.bytes, text);
}

bool view_bench_payload_is(const unsigned char *payload, uint32_t bytes, const view_bench_reply *reply) {
    return counts_view_bench_payload_sized(payload, bytes, reply, core_str_from_cstr(reply->text));
}

bool counts_view_bench_only_reply(const view_bench_reply *reply) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (evtest_output_count(&kit.bench) != 1u) return false;
    if (!evtest_output(&kit.bench, 0, &head, &payload) || head.kind != COUNTS_CALL_REPLY) return false;
    return view_bench_payload_is(payload, head.len, reply);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    view_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    view_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

void counts_view_bench_direct(const counts_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_book *book) {
    ev_view view = {.tail = (const unsigned char *)tail, .tail_bytes = tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch};
    unsigned char payload[COUNTS_ANSWERED_BYTES];
    ev_head head = {.len = COUNTS_ANSWERED_BYTES + tail_bytes, .kind = COUNTS_ANSWERED, .seq = 1, .time_us = 1};
    memcpy(payload, answered, sizeof payload);
    memset(book, 0, sizeof *book);
    counts_view_module.handlers[0].handle(&view, &head, payload, &out);
}
