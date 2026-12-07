#include <string.h>

#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum { TAIL_MAX = 160 };

static _Alignas(8) unsigned char sent[BENCH_REPLY_CAP];

evtest_rc cal_bench_send(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_span *tail) {
    uint32_t tail_bytes = tail == NULL ? 0u : tail->count;
    evtest_event event = {.kind = kind, .len = fixed_bytes + tail_bytes, .payload = sent, .time_us = cal_bench_step_time(),
                          .stored = true};
    if (fixed_bytes + tail_bytes > sizeof sent) return EVTEST_ARG;
    memset(sent, 0, sizeof sent);
    memcpy(sent, fixed, fixed_bytes);
    if (tail_bytes > 0) memcpy(sent + fixed_bytes, tail->bytes, tail_bytes);
    return evtest_kit_step(cal_bench_kit(), &event);
}

evtest_rc bench_send_fixed(uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    return cal_bench_send(kind, fixed, fixed_bytes, NULL);
}

evtest_rc bench_put_event(const calendar_put_event *core) {
    return bench_send_fixed(CALENDAR_PUT_EVENT, core, sizeof *core);
}

evtest_rc bench_put_text_bytes(uint16_t kind, unsigned number, const uint8_t *bytes, uint32_t count) {
    calendar_put_name head = {.text_bytes = (uint16_t)count};
    cal_bench_id(head.event_id, number);
    bench_span tail = {bytes, count};
    return cal_bench_send(kind, &head, sizeof head, &tail);
}

evtest_rc bench_put_text(uint16_t kind, unsigned number, const char *text) {
    return bench_put_text_bytes(kind, number, (const uint8_t *)text, (uint32_t)strlen(text));
}

evtest_rc bench_put_brand_of(const calendar_put_brand *head, const char *tail, uint32_t tail_bytes) {
    bench_span span = {tail, tail_bytes};
    return cal_bench_send(CALENDAR_PUT_BRAND, head, sizeof *head, &span);
}

evtest_rc bench_put_brand(uint8_t brand, const char *name, const char *url) {
    char tail[TAIL_MAX];
    calendar_put_brand head = {.brand = brand, .name_bytes = (uint8_t)strlen(name), .url_bytes = (uint8_t)strlen(url)};
    memcpy(tail, name, head.name_bytes);
    memcpy(tail + head.name_bytes, url, head.url_bytes);
    return bench_put_brand_of(&head, tail, (uint32_t)head.name_bytes + head.url_bytes);
}

evtest_rc cal_bench_drop_event(uint32_t number) {
    calendar_drop_event drop;
    cal_bench_id(drop.event_id, number);
    return bench_send_fixed(CALENDAR_DROP_EVENT, &drop, sizeof drop);
}

evtest_rc bench_put_event_series(unsigned event, unsigned series) {
    calendar_put_event_series link;
    cal_bench_id(link.event_id, event);
    bench_series_id(link.series_id, series);
    return bench_send_fixed(CALENDAR_PUT_EVENT_SERIES, &link, sizeof link);
}

evtest_rc bench_put_series_bytes(unsigned number, const uint8_t *bytes, uint32_t count) {
    calendar_put_series head = {.name_bytes = (uint16_t)count};
    bench_series_id(head.series_id, number);
    bench_span tail = {bytes, count};
    return cal_bench_send(CALENDAR_PUT_SERIES, &head, sizeof head, &tail);
}

evtest_rc bench_put_series(unsigned number, const char *name) {
    return bench_put_series_bytes(number, (const uint8_t *)name, (uint32_t)strlen(name));
}

evtest_rc bench_drop_series(unsigned number) {
    calendar_drop_series drop;
    bench_series_id(drop.series_id, number);
    return bench_send_fixed(CALENDAR_DROP_SERIES, &drop, sizeof drop);
}

evtest_rc bench_event_gap(unsigned after, unsigned before, uint8_t bounds) {
    calendar_drop_event_gap gap = {.bounds = bounds};
    cal_bench_id(gap.after, after);
    cal_bench_id(gap.before, before);
    return bench_send_fixed(CALENDAR_DROP_EVENT_GAP, &gap, sizeof gap);
}

evtest_rc bench_series_gap(unsigned after, unsigned before, uint8_t bounds) {
    calendar_drop_event_gap gap = {.bounds = bounds};
    bench_series_id(gap.after, after);
    bench_series_id(gap.before, before);
    return bench_send_fixed(CALENDAR_DROP_SERIES_GAP, &gap, sizeof gap);
}

uint32_t bench_outputs(void) {
    return evtest_output_count(&cal_bench_kit()->bench);
}

static const unsigned char *output_of(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    if (!evtest_output(&cal_bench_kit()->bench, index, head, &payload)) return NULL;
    return payload;
}

uint16_t cal_bench_kind(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? BENCH_NO_KIND : head.kind;
}

int64_t cal_bench_time(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? INT64_MIN : head.time_us;
}

uint64_t bench_cause(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? UINT64_MAX : head.cause;
}

const unsigned char *cal_bench_payload(uint32_t index) {
    ev_head head;
    return output_of(index, &head);
}

uint32_t cal_bench_length(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? UINT32_MAX : head.len;
}

calendar_rejected cal_bench_rejected(uint32_t index) {
    ev_head head;
    calendar_rejected rejected;
    const unsigned char *payload = output_of(index, &head);
    memset(&rejected, 0xEE, sizeof rejected);
    if (payload != NULL && head.kind == CALENDAR_REJECTED) memcpy(&rejected, payload, sizeof rejected);
    return rejected;
}

bool bench_only_rejected(uint8_t reason, const uint8_t subject[16]) {
    calendar_rejected rejected = cal_bench_rejected(0);
    return bench_outputs() == 1 && cal_bench_kind(0) == CALENDAR_REJECTED && rejected.reason == reason &&
           memcmp(rejected.subject, subject, 16) == 0;
}

bool cal_bench_only_kind(uint16_t kind) {
    return bench_outputs() == 1 && cal_bench_kind(0) == kind;
}

unsigned bench_removed_number(uint32_t index) {
    const unsigned char *payload = cal_bench_payload(index);
    return payload == NULL ? UINT32_MAX : cal_bench_number_of(payload);
}

bool bench_keep(uint32_t index, bench_fact *fact) {
    ev_head head;
    const unsigned char *payload = output_of(index, &head);
    if (payload == NULL || head.len > sizeof fact->bytes) return false;
    fact->kind = head.kind;
    fact->length = head.len;
    memcpy(fact->bytes, payload, head.len);
    return true;
}
