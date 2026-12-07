#include <string.h>

#include "systems/money/books/monthcheck/tests/monthcheck_bench.h"

enum { TITLE_BYTES = 8, MONTH_BYTES = 4, BYTE_BITS = 8, CLOSES_AT = 4 };

evtest_rc monthcheck_bench_opened(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char payload[sizeof(notify_opened) + TITLE_BYTES];
    notify_opened opened = {.kind = kind, .title_bytes = TITLE_BYTES, .night = 0, .amount_cents = 1};
    memcpy(opened.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(payload, &opened, sizeof opened);
    memcpy(payload + sizeof opened, "Opened!!", TITLE_BYTES);
    return monthcheck_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, payload, sizeof payload);
}

evtest_rc monthcheck_bench_rejected(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_rejected rejected = {.notification = 0, .kind = kind, .reason = 9};
    memcpy(rejected.subject, subject, BOOKS_SUBJECT_BYTES);
    return monthcheck_bench_fold(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected);
}

evtest_rc monthcheck_bench_fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char payload[sizeof(notify_raise) + TITLE_BYTES];
    notify_raise raise = {.kind = kind, .title_bytes = TITLE_BYTES, .night = 0, .amount_cents = 1};
    memcpy(raise.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(payload, &raise, sizeof raise);
    memcpy(payload + sizeof raise, "Raised!!", TITLE_BYTES);
    return monthcheck_bench_fold(MONEY_FOREIGN_NOTIFY_RAISE, payload, sizeof payload);
}

uint32_t monthcheck_bench_outputs(void) {
    return evtest_output_count(&monthcheck_bench_kit()->bench);
}

uint32_t monthcheck_bench_count(uint16_t kind) {
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < monthcheck_bench_outputs(); index++) {
        if (evtest_output(&monthcheck_bench_kit()->bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool monthcheck_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < monthcheck_bench_outputs(); index++) {
        if (!evtest_output(&monthcheck_bench_kit()->bench, index, head, payload) || head->kind != kind) continue;
        if (found == nth) return true;
        found++;
    }
    return false;
}

uint64_t monthcheck_bench_seq_of(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    return monthcheck_bench_output(kind, 0, &head, &payload) ? head.seq : 0u;
}

bool monthcheck_bench_raised(notify_raise *raise) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(raise, 0, sizeof *raise);
    if (monthcheck_bench_count(MONEY_FOREIGN_NOTIFY_RAISE) != 1) return false;
    if (!monthcheck_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload) || head.len < sizeof *raise) return false;
    memcpy(raise, payload, sizeof *raise);
    return head.len == sizeof *raise + raise->title_bytes;
}

bool monthcheck_bench_raised_about(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_raise raise;
    if (!monthcheck_bench_raised(&raise)) return false;
    return raise.kind == kind && memcmp(raise.subject, subject, BOOKS_SUBJECT_BYTES) == 0;
}

static void month_at(uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset, const char *month) {
    uint32_t bits = (uint32_t)world_day(month);
    for (uint32_t index = 0; index < MONTH_BYTES; index++) {
        subject[offset + index] = (uint8_t)(bits >> (BYTE_BITS * index));
    }
}

void bench_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], const char *month, uint8_t closes) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    month_at(subject, 0, month);
    subject[CLOSES_AT] = closes;
}

void bench_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, const char *month) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    subject[0] = number;
    month_at(subject, 1, month);
}
