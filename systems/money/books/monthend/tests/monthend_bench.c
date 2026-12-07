#include "systems/money/books/monthend/tests/monthend_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 8388608 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static monthend_state instance_state;
static evtest_kit kit;
static direct_sink seen;
static direct_sink fallback;
static uint32_t direct_uses;

static const ev_instance instances[] = {
    {.module = &monthend_module, .state = &instance_state, .state_bytes = sizeof instance_state},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {BOOKS_MONTHEND_CONFIRM, &books_monthend_confirm_entry},
    {BOOKS_MONTHEND_SET_SUPPLIER_CLASS, &books_monthend_set_supplier_class_entry},
    {BOOKS_MONTHEND_REOPEN, &books_monthend_reopen_entry},
};

bool monthend_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "books.monthend",
                            .area = area, .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    direct_uses = 0;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *monthend_bench_kit(void) {
    return &kit;
}

const monthend_months *bench_months(void) {
    return evtest_state(&kit.bench, "books.months", NULL);
}

bool monthend_bench_preset(const monthend_months *months) {
    return evtest_kit_preset(&kit, "books.months", months, sizeof *months) == EVTEST_OK;
}

bool monthend_bench_fold(uint16_t kind, const void *payload, uint32_t length, int64_t seconds) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = seconds * BENCH_MICROS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

evtest_rc monthend_bench_deliver(const bench_request *request) {
    evtest_event event = {.kind = request->kind, .len = request->length, .payload = request->payload,
                          .time_us = request->seconds * BENCH_MICROS, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_outputs(&kit);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= SINK_RECORDS || length > SINK_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < monthend_module.handler_count; index++) {
        if (monthend_module.handlers[index].kind == kind) return &monthend_module.handlers[index];
    }
    return NULL;
}

void monthend_bench_direct(const bench_request *request, const monthend_months *months, int64_t time_us, direct_sink *sink) {
    ev_view_read reads[1] = {{.state = months, .bytes = sizeof(monthend_months)}};
    ev_view view = {.reads = reads, .read_count = 1};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = request->length, .kind = request->kind, .seq = 1, .time_us = time_us};
    const ev_handler *handler = handler_of(request->kind);
    memset(sink, 0, sizeof *sink);
    if (handler != NULL) handler->handle(&view, &head, (const unsigned char *)request->payload, &out);
}

call_request monthend_bench_call(uint32_t person) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = person, .tool = BENCH_TOOL,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

uint32_t monthend_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t monthend_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

const unsigned char *monthend_bench_payload(uint32_t index, uint32_t *length) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return NULL;
    if (length != NULL) *length = head.len;
    return payload;
}

bool monthend_bench_answered(uint32_t index, books_answered *answered) {
    uint32_t length = 0;
    const unsigned char *payload = monthend_bench_payload(index, &length);
    uint16_t kind = monthend_bench_kind(index);
    if (payload == NULL || length < sizeof *answered) return false;
    if (kind != BOOKS_ANSWERED_STATUS && kind != BOOKS_ANSWERED_PNL) return false;
    memcpy(answered, payload, sizeof *answered);
    return true;
}

static void copy_outputs(void) {
    memset(&seen, 0, sizeof seen);
    for (uint32_t index = 0; index < monthend_bench_count() && index < SINK_RECORDS; index++) {
        uint32_t length = 0;
        const unsigned char *payload = monthend_bench_payload(index, &length);
        seen.kinds[index] = monthend_bench_kind(index);
        seen.lengths[index] = length;
        if (payload != NULL && length <= SINK_RECORD_BYTES) memcpy(seen.bytes[index], payload, length);
        seen.commits++;
    }
}

static bool is_fact(uint16_t kind) {
    return kind == BOOKS_MONTHEND_MARKED || kind == BOOKS_MONTHEND_CLASS_SET || kind == BOOKS_MONTHEND_REOPENED;
}

static bool fold_sink(const direct_sink *sink, int64_t seconds) {
    for (uint32_t index = 0; index < sink->commits && index < SINK_RECORDS; index++) {
        if (!is_fact(sink->kinds[index]) && sink->kinds[index] != BOOKS_MONTHEND_REJECTED) continue;
        if (!monthend_bench_fold(sink->kinds[index], sink->bytes[index], sink->lengths[index], seconds)) return false;
    }
    return true;
}

static uint8_t decode_pair(const direct_sink *sink, const books_answered *answered) {
    if (is_fact(sink->kinds[0]) && answered->outcome == BOOKS_OUTCOME_DONE) return BENCH_ACCEPTED;
    if (sink->kinds[0] != BOOKS_MONTHEND_REJECTED || answered->outcome != BOOKS_OUTCOME_REFUSED) return BENCH_ODD;
    return answered->reason == sink->bytes[0][offsetof(books_monthend_rejected, reason)] ? answered->reason : BENCH_ODD;
}

static uint8_t decode(const direct_sink *sink) {
    books_answered answered;
    uint32_t last = sink->commits;
    if (last == 0u || last > SINK_RECORDS || sink->lengths[last - 1u] < sizeof answered) return BENCH_ODD;
    memcpy(&answered, sink->bytes[last - 1u], sizeof answered);
    if (last == 1u) return answered.outcome == BOOKS_OUTCOME_UNCHANGED ? BENCH_NOTHING : BENCH_ODD;
    return last == 2u ? decode_pair(sink, &answered) : BENCH_ODD;
}

uint8_t monthend_bench_outcome(const bench_request *request) {
    evtest_rc delivered = monthend_bench_deliver(request);
    if (delivered == EVTEST_OK) {
        copy_outputs();
        return decode(&seen);
    }
    if (delivered != EVTEST_INVALID) return BENCH_ODD;
    direct_uses++;
    monthend_bench_direct(request, bench_months(), request->seconds * BENCH_MICROS, &fallback);
    if (!fold_sink(&fallback, request->seconds)) return BENCH_ODD;
    return decode(&fallback);
}

uint32_t bench_direct_folds(void) {
    return direct_uses;
}
