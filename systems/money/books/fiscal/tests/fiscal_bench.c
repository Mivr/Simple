#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { AREA_BYTES = 262144, STEP_BYTES = 65536, JOURNAL_BYTES = 8388608, NIGHT_TIME_US = 1795600000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static fiscal_state instance_state;
static fiscal_state direct_state;
static fiscal_state before;
static evtest_kit kit;
static bool refusing;
static bool direct_mode;
static bool bookless;
static int64_t step_time_us;
static bench_record sink[BENCH_RECORDS];
static uint32_t sink_reserves;
static uint32_t sink_commits;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, BOOKS_MONTHEND_SET_DEVICE, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = BOOKS_FISCAL_DEVICE_SET, .least = sizeof(books_fiscal_device_set),
     .entry = &books_fiscal_device_set_entry, .handle = refuser_on_fact},
    {.kind = BOOKS_FISCAL_REPORT_SET, .least = sizeof(books_fiscal_report_set),
     .entry = &books_fiscal_report_set_entry, .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "books.refuser", .handlers = refuser_handlers, .handler_count = 2};

static const ev_instance instances[] = {
    {.module = &fiscal_module, .state = &instance_state, .state_bytes = sizeof instance_state},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {.name = "books", .catalog = &books_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {BOOKS_MONTHEND_SET_DEVICE, &books_monthend_set_device_entry},
    {BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &books_monthend_submit_fiscal_report_entry},
};

static void reset(bool direct) {
    direct_mode = direct;
    refusing = false;
    bookless = false;
    step_time_us = (int64_t)NIGHT_TIME_US * BENCH_MICROS;
    sink_reserves = 0;
    sink_commits = 0;
    memset(&direct_state, 0, sizeof direct_state);
    bench_sales_reset();
}

bool fiscal_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "books.fiscal", .area = area,
                            .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    reset(false);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool fiscal_bench_open_direct(void) {
    reset(true);
    return true;
}

bool fiscal_bench_direct(void) {
    return direct_mode;
}

evtest_kit *fiscal_bench_kit(void) {
    return &kit;
}

const fiscal_book *fiscal_bench_book(void) {
    return direct_mode ? &direct_state.book : &instance_state.book;
}

bool fiscal_bench_preset(const fiscal_book *image) {
    if (direct_mode) {
        memcpy(&direct_state.book, image, sizeof *image);
        return true;
    }
    return evtest_kit_preset(&kit, "books.fiscal", image, sizeof *image) == EVTEST_OK;
}

void fiscal_bench_refusing(bool value) {
    refusing = value;
}

void bench_bookless(bool value) {
    bookless = value;
}

void fiscal_bench_at(int64_t time_us) {
    step_time_us = time_us;
}

int64_t bench_now_us(void) {
    return step_time_us;
}

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    uint32_t index = sink_reserves++;
    (void)out;
    if (index >= BENCH_RECORDS || length > BENCH_RECORD_BYTES) return NULL;
    sink[index].kind = kind;
    sink[index].length = length;
    memset(sink[index].bytes, 0, sizeof sink[index].bytes);
    return sink[index].bytes;
}

static void sink_commit(ev_out *out) {
    (void)out;
    sink_commits++;
}

static const ev_fold *fold_of(uint16_t kind) {
    const ev_selector *selector = &fiscal_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < fiscal_module.handler_count; index++) {
        if (fiscal_module.handlers[index].kind == kind) return &fiscal_module.handlers[index];
    }
    return NULL;
}

static bool direct_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    static _Alignas(8) unsigned char copy[BENCH_RECORD_BYTES];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = step_time_us};
    const ev_fold *fold = fold_of(kind);
    if (fold == NULL || bytes < fold->least || bytes > sizeof copy) return false;
    memcpy(copy, payload, bytes);
    fold->fold(&direct_state.book, &head, copy);
    return true;
}

static evtest_rc direct_send(uint16_t kind, const void *payload, uint32_t bytes) {
    static _Alignas(8) unsigned char copy[BENCH_RECORD_BYTES];
    ev_view_read reads[1] = {{.state = &direct_state.book, .bytes = sizeof(fiscal_book)}};
    ev_view view = {.reads = reads, .read_count = bookless ? 0u : 1u, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit};
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = step_time_us};
    const ev_handler *handler = handler_of(kind);
    sink_reserves = 0;
    sink_commits = 0;
    if (handler == NULL || bytes < handler->least || bytes > sizeof copy) return EVTEST_INVALID;
    memcpy(copy, payload, bytes);
    handler->handle(&view, &head, copy, &out);
    for (uint32_t index = 0; index < sink_commits && index < BENCH_RECORDS; index++) {
        (void)direct_fold(sink[index].kind, sink[index].bytes, sink[index].length);
    }
    return EVTEST_OK;
}

evtest_rc fiscal_bench_send(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = step_time_us, .stored = true};
    if (direct_mode) return direct_send(kind, payload, bytes);
    return evtest_kit_step(&kit, &event);
}

bool fiscal_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = step_time_us, .stored = true};
    if (direct_mode) return direct_fold(kind, payload, bytes);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool fiscal_bench_refold_same(void) {
    if (direct_mode) return false;
    memcpy(&before, &instance_state, sizeof before);
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return memcmp(&before, &instance_state, sizeof before) == 0;
}

uint32_t fiscal_bench_outputs(void) {
    return direct_mode ? sink_commits : evtest_output_count(&kit.bench);
}

bool fiscal_bench_output_at(uint32_t index, bench_record *record) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(record, 0, sizeof *record);
    if (index >= fiscal_bench_outputs() || index >= BENCH_RECORDS) return false;
    if (direct_mode) {
        *record = sink[index];
        return true;
    }
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.len > BENCH_RECORD_BYTES) return false;
    record->kind = head.kind;
    record->length = head.len;
    memcpy(record->bytes, payload, head.len);
    return true;
}

uint16_t fiscal_bench_kind(uint32_t index) {
    static bench_record record;
    return fiscal_bench_output_at(index, &record) ? record.kind : BENCH_NO_KIND;
}

books_answered fiscal_bench_answered(void) {
    static bench_record record;
    books_answered answered;
    uint32_t outputs = fiscal_bench_outputs();
    memset(&answered, 0, sizeof answered);
    if (outputs == 0 || !fiscal_bench_output_at(outputs - 1u, &record)) return answered;
    if (record.kind != BOOKS_ANSWERED_DEVICES || record.length != sizeof answered) return answered;
    memcpy(&answered, record.bytes, sizeof answered);
    return answered;
}

books_fiscal_rejected fiscal_bench_rejected(void) {
    static bench_record record;
    books_fiscal_rejected rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    for (uint32_t index = 0; index < fiscal_bench_outputs(); index++) {
        if (!fiscal_bench_output_at(index, &record) || record.kind != BOOKS_FISCAL_REJECTED) continue;
        if (record.length == sizeof rejected) memcpy(&rejected, record.bytes, sizeof rejected);
    }
    return rejected;
}

bool bench_answer_is(uint8_t outcome, uint8_t reason) {
    books_answered answered = fiscal_bench_answered();
    return answered.outcome == outcome && answered.reason == reason;
}
