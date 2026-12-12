#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { SUBJECT_NUMBER_BYTES = 4, NO_RUN = 1000 };

static char title_text[NOTIFY_TITLE_MAX];
static _Alignas(8) unsigned char packed[sizeof(notify_raise) + NOTIFY_TITLE_MAX];

evtest_rc watch_bench_step_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = false};
    watch_bench_time(time_us);
    return evtest_kit_step(bench_kit(), &event);
}

evtest_rc watch_bench_tick(int64_t now_s) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    return watch_bench_step_at(INVOICES_CLOCK_TICK, &tick, sizeof tick, watch_bench_us(now_s));
}

evtest_rc watch_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = watch_bench_us(BENCH_NOW_S),
                          .stored = stored};
    return evtest_kit_fold(bench_kit(), &event);
}

bool bench_open_raised(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!watch_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload) || head.len > sizeof packed) return false;
    memcpy(packed, payload, head.len);
    return watch_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, packed, head.len, false) == EVTEST_OK;
}

uint32_t bench_tick_open(int64_t now_s) {
    uint32_t raised;
    if (watch_bench_tick(now_s) != EVTEST_OK) return NO_RUN;
    raised = watch_bench_count(MONEY_FOREIGN_NOTIFY_RAISE);
    if (raised != 1) return raised;
    return bench_open_raised() ? raised : NO_RUN;
}

static uint32_t pack_notify(uint16_t kind, uint32_t invoice, const char *title) {
    notify_raise raise = {.kind = kind, .title_bytes = (uint16_t)strlen(title), .night = 0, .amount_cents = 1};
    memcpy(raise.subject, &invoice, SUBJECT_NUMBER_BYTES);
    memcpy(packed, &raise, sizeof raise);
    memcpy(packed + sizeof raise, title, raise.title_bytes);
    return (uint32_t)sizeof raise + raise.title_bytes;
}

evtest_rc watch_bench_opened(uint16_t kind, uint32_t invoice) {
    return watch_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, packed, pack_notify(kind, invoice, "Opened!!"), false);
}

evtest_rc watch_bench_fold_raise(uint16_t kind, uint32_t invoice) {
    return watch_bench_fold(MONEY_FOREIGN_NOTIFY_RAISE, packed, pack_notify(kind, invoice, "Raised!!"), false);
}

evtest_rc watch_bench_rejected(uint16_t kind, uint32_t invoice) {
    notify_rejected rejected = {.notification = 0, .kind = kind, .reason = NOTIFY_REJECT_BAD_FIELD};
    memcpy(rejected.subject, &invoice, SUBJECT_NUMBER_BYTES);
    return watch_bench_fold(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, false);
}

evtest_rc watch_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = 9, .emit_kind = 9, .origin_system = origin_system};
    evtest_event event = {.kind = EV_KIND_STEP_REFUSED, .len = sizeof refusal, .payload = &refusal,
                          .time_us = watch_bench_us(BENCH_NOW_S + 30), .stored = true};
    evtest_rc delivered;
    watch_bench_time(event.time_us);
    delivered = evtest_kit_deliver(bench_kit(), &event);
    if (delivered != EVTEST_OK) return delivered;
    return evtest_kit_fold_delivery(bench_kit(), &event);
}

uint32_t watch_bench_count(uint16_t kind) {
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit()->bench); index++) {
        if (evtest_output(&bench_kit()->bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool watch_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit()->bench); index++) {
        if (!evtest_output(&bench_kit()->bench, index, head, payload) || head->kind != kind) continue;
        if (found == nth) return true;
        found++;
    }
    return false;
}

uint64_t watch_bench_seq_of(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    return watch_bench_output(kind, 0, &head, &payload) ? head.seq : 0u;
}

bool watch_bench_raised(notify_raise *raise, core_str_t *title) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(raise, 0, sizeof *raise);
    *title = (core_str_t){NULL, 0};
    if (watch_bench_count(MONEY_FOREIGN_NOTIFY_RAISE) != 1) return false;
    if (!watch_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload)) return false;
    memcpy(raise, payload, sizeof *raise);
    if (raise->title_bytes > sizeof title_text || head.len != sizeof *raise + raise->title_bytes) return false;
    memcpy(title_text, payload + sizeof *raise, raise->title_bytes);
    *title = (core_str_t){title_text, raise->title_bytes};
    return true;
}

bool bench_raised_about(uint32_t invoice) {
    notify_raise raise;
    core_str_t title;
    uint8_t expected[NOTIFY_SUBJECT_BYTES] = {0};
    memcpy(expected, &invoice, SUBJECT_NUMBER_BYTES);
    if (!watch_bench_raised(&raise, &title)) return false;
    return raise.kind == INVOICES_NOTIFY_UNPAID && memcmp(raise.subject, expected, sizeof expected) == 0;
}

bool watch_bench_titled(const char *expected) {
    notify_raise raise;
    core_str_t title;
    return watch_bench_raised(&raise, &title) && watch_bench_is(title, expected);
}

bool watch_bench_is(core_str_t value, const char *expected) {
    size_t length = strlen(expected);
    return value.len == length && (length == 0 || memcmp(value.ptr, expected, length) == 0);
}

bool bench_only_refused_about(uint32_t invoice) {
    invoices_raise_refused refused;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t expected[INVOICES_SUBJECT_BYTES] = {0};
    memcpy(expected, &invoice, SUBJECT_NUMBER_BYTES);
    if (evtest_output_count(&bench_kit()->bench) != 1) return false;
    if (!watch_bench_output(INVOICES_RAISE_REFUSED, 0, &head, &payload)) return false;
    memcpy(&refused, payload, sizeof refused);
    return refused.kind == INVOICES_NOTIFY_UNPAID && memcmp(refused.subject, expected, sizeof expected) == 0;
}
