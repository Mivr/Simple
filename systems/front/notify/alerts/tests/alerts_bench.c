#include "systems/front/notify/alerts/tests/alerts_bench.h"

#include <stdio.h>
#include <string.h>

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 1048576 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(8) unsigned char sent[BENCH_TEXT_MAX];
static _Alignas(8) unsigned char expected[BENCH_TEXT_MAX];
static alerts_state instance_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_opened(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, NOTIFY_REFUSED, NOTIFY_REFUSED_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = NOTIFY_OPENED, .least = sizeof(notify_opened), .entry = &notify_opened_entry,
     .handle = refuser_on_opened},
    {.kind = NOTIFY_DONE, .least = sizeof(notify_done), .entry = &notify_done_entry, .handle = refuser_on_opened},
};

static const ev_module refuser_module = {.name = "notify.refuser", .handlers = refuser_handlers, .handler_count = 2};

static const ev_instance instances[] = {
    {.module = &alerts_module, .state = &instance_state, .state_bytes = sizeof instance_state},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {.name = "notify", .catalog = &notify_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {NOTIFY_RAISE, &notify_raise_entry},
    {NOTIFY_MARK_DONE, &notify_mark_done_entry},
};

void alerts_bench_subject(uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t number) {
    memset(subject, 0, NOTIFY_SUBJECT_BYTES);
    for (uint32_t place = 0; place < 4u; place++) subject[place] = (uint8_t)(number >> (8u * place));
}

bench_raise alerts_bench_spec(uint16_t kind, uint32_t number) {
    return (bench_raise){.kind = kind, .number = number, .night = BENCH_NIGHT, .amount = BENCH_AMOUNT,
                         .title = "Invoice 0000123 not paid"};
}

int64_t alerts_bench_now_us(void) {
    return (int64_t)BENCH_NOW_S * 1000000;
}

int64_t alerts_bench_later_us(void) {
    return alerts_bench_now_us() + (int64_t)3600 * 1000000;
}

bool alerts_bench_open(void) {
    evtest_config config = {.system_name = "front", .subsystem = &subsystem, .module = "notify.alerts",
                            .area = area, .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *alerts_bench_kit(void) {
    return &kit;
}

const alerts_list *alerts_bench_list(void) {
    return evtest_state(&kit.bench, "notify.list", NULL);
}

void alerts_bench_refusing(bool value) {
    refusing = value;
}

void alerts_bench_preset_used(uint32_t used) {
    static alerts_list preset;
    preset = *alerts_bench_list();
    preset.note_used = used;
    (void)evtest_kit_preset(&kit, "notify.list", &preset, sizeof preset);
}

static uint32_t pack(const void *fixed, uint32_t fixed_bytes, const char *tail) {
    uint32_t tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail);
    if (fixed_bytes + tail_bytes > sizeof sent) return 0;
    memset(sent, 0, sizeof sent);
    memcpy(sent, fixed, fixed_bytes);
    if (tail_bytes > 0u) memcpy(sent + fixed_bytes, tail, tail_bytes);
    return fixed_bytes + tail_bytes;
}

static evtest_event event_of(uint16_t kind, uint32_t length, int64_t time_us) {
    return (evtest_event){.kind = kind, .len = length, .payload = sent, .time_us = time_us, .stored = true};
}

evtest_rc alerts_bench_fold(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    evtest_event event = event_of(kind, pack(fixed, fixed_bytes, tail), alerts_bench_now_us());
    return evtest_kit_fold(&kit, &event);
}

evtest_rc alerts_bench_deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    evtest_event event = event_of(kind, pack(fixed, fixed_bytes, tail), alerts_bench_now_us());
    return evtest_kit_deliver(&kit, &event);
}

static notify_opened opened_of(const bench_raise *spec) {
    notify_opened opened = {.kind = spec->kind, .title_bytes = (uint16_t)strlen(spec->title), .night = spec->night,
                            .amount_cents = spec->amount};
    alerts_bench_subject(opened.subject, spec->number);
    return opened;
}

evtest_rc alerts_bench_fold_opened(const bench_raise *spec, int64_t time_us) {
    notify_opened opened = opened_of(spec);
    evtest_event event = event_of(NOTIFY_OPENED, pack(&opened, sizeof opened, spec->title), time_us);
    return evtest_kit_fold(&kit, &event);
}

evtest_rc alerts_bench_fold_done(const bench_mark *mark, int64_t time_us) {
    notify_done done = {.notification = mark->notification, .person = mark->person,
                        .note_bytes = mark->note == NULL ? 0u : (uint16_t)strlen(mark->note)};
    evtest_event event = event_of(NOTIFY_DONE, pack(&done, sizeof done, mark->note), time_us);
    return evtest_kit_fold(&kit, &event);
}

evtest_rc alerts_bench_fold_rejected(uint16_t kind, uint32_t number, uint8_t reason) {
    notify_rejected rejected = {.kind = kind, .reason = reason};
    alerts_bench_subject(rejected.subject, number);
    return alerts_bench_fold(NOTIFY_REJECTED, &rejected, sizeof rejected, NULL);
}

evtest_rc alerts_bench_fold_refused(uint32_t notification, uint8_t request, uint8_t reason) {
    notify_refused refused = {.notification = notification, .request = request, .reason = reason};
    return alerts_bench_fold(NOTIFY_REFUSED, &refused, sizeof refused, NULL);
}

uint32_t alerts_bench_record(uint16_t kind, uint32_t number) {
    bench_raise spec = alerts_bench_spec(kind, number);
    uint32_t before = alerts_bench_list()->n_records;
    if (alerts_bench_fold_opened(&spec, alerts_bench_now_us()) != EVTEST_OK) return 0;
    return alerts_bench_list()->n_records == before + 1u ? before + 1u : 0u;
}

bool alerts_bench_fill(uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        if (alerts_bench_record(NOTIFY_KIND_INVOICE_UNPAID, number) != number) return false;
    }
    return true;
}

call_request alerts_bench_call(uint32_t person) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = person, .tool = 1, .caller = CALL_CALLER_PERSON};
    return call;
}

evtest_rc alerts_bench_raise(const bench_raise *spec, bool step) {
    notify_raise raise = {.kind = spec->kind, .title_bytes = (uint16_t)strlen(spec->title), .night = spec->night,
                          .amount_cents = spec->amount};
    evtest_event event;
    alerts_bench_subject(raise.subject, spec->number);
    event = event_of(NOTIFY_RAISE, pack(&raise, sizeof raise, spec->title), alerts_bench_now_us());
    return step ? evtest_kit_step(&kit, &event) : evtest_kit_deliver(&kit, &event);
}

evtest_rc alerts_bench_mark(const bench_mark *mark, bool step) {
    notify_mark_done request = {.call = alerts_bench_call(mark->person), .notification = mark->notification,
                                .note_bytes = mark->note == NULL ? 0u : (uint16_t)strlen(mark->note)};
    evtest_event event = event_of(NOTIFY_MARK_DONE, pack(&request, sizeof request, mark->note),
                                  alerts_bench_later_us());
    return step ? evtest_kit_step(&kit, &event) : evtest_kit_deliver(&kit, &event);
}

uint16_t alerts_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

uint32_t alerts_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

typedef struct expectation {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *tail;
} expectation;

static bool matches(uint32_t index, const expectation *wanted) {
    uint32_t tail_bytes = wanted->tail == NULL ? 0u : (uint32_t)strlen(wanted->tail);
    evtest_expect want = {.kind = wanted->kind, .len = wanted->fixed_bytes + tail_bytes, .payload = expected};
    if (wanted->fixed_bytes + tail_bytes > sizeof expected) return false;
    memset(expected, 0, sizeof expected);
    memcpy(expected, wanted->fixed, wanted->fixed_bytes);
    if (tail_bytes > 0u) memcpy(expected + wanted->fixed_bytes, wanted->tail, tail_bytes);
    return evtest_output_is(&kit.bench, index, &want);
}

bool alerts_bench_opened(uint32_t index, const bench_raise *spec) {
    notify_opened opened = opened_of(spec);
    return matches(index, &(expectation){NOTIFY_OPENED, &opened, sizeof opened, spec->title});
}

bool alerts_bench_rejected(uint32_t index, const bench_raise *spec, uint8_t reason) {
    notify_rejected rejected = {.kind = spec->kind, .reason = reason};
    alerts_bench_subject(rejected.subject, spec->number);
    return matches(index, &(expectation){NOTIFY_REJECTED, &rejected, sizeof rejected, NULL});
}

bool alerts_bench_refused(uint32_t index, uint32_t notification, uint8_t reason) {
    notify_refused refused = {.notification = notification, .request = NOTIFY_REQUEST_MARK_DONE, .reason = reason};
    return matches(index, &(expectation){NOTIFY_REFUSED, &refused, sizeof refused, NULL});
}

bool alerts_bench_done(uint32_t index, const bench_mark *mark) {
    notify_done done = {.notification = mark->notification, .person = mark->person,
                        .note_bytes = mark->note == NULL ? 0u : (uint16_t)strlen(mark->note)};
    return matches(index, &(expectation){NOTIFY_DONE, &done, sizeof done, mark->note});
}

bool alerts_bench_answered(uint32_t index, const bench_answer *answer) {
    notify_answered answered = {.call = alerts_bench_call(answer->person), .notification = answer->notification,
                                .outcome = answer->outcome, .reason = answer->reason,
                                .note_given = answer->note_given};
    return matches(index, &(expectation){NOTIFY_ANSWERED, &answered, sizeof answered, NULL});
}

bench_answer alerts_bench_answer(uint32_t notification, uint8_t outcome, uint8_t reason) {
    return (bench_answer){.notification = notification, .person = BENCH_PERSON, .outcome = outcome, .reason = reason};
}
