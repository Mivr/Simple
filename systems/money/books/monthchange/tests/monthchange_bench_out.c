#include <string.h>

#include "systems/money/books/monthchange/tests/monthchange_bench.h"

enum { TITLE_BYTES = 8, CLOSES_AT = 4 };

evtest_rc monthchange_bench_opened(const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char payload[sizeof(notify_opened) + TITLE_BYTES];
    notify_opened opened = {.kind = BOOKS_NOTIFY_CLOSED_CHANGED, .title_bytes = TITLE_BYTES, .night = 0, .amount_cents = 1};
    memcpy(opened.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(payload, &opened, sizeof opened);
    memcpy(payload + sizeof opened, "Opened!!", TITLE_BYTES);
    return monthchange_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, payload, sizeof payload);
}

evtest_rc monthchange_bench_rejected(const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_rejected rejected = {.notification = 0, .kind = BOOKS_NOTIFY_CLOSED_CHANGED, .reason = 9};
    memcpy(rejected.subject, subject, BOOKS_SUBJECT_BYTES);
    return monthchange_bench_fold(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected);
}

evtest_rc monthchange_bench_fold_raise(const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char payload[sizeof(notify_raise) + TITLE_BYTES];
    notify_raise raise = {.kind = BOOKS_NOTIFY_CLOSED_CHANGED, .title_bytes = TITLE_BYTES, .night = 0, .amount_cents = 1};
    memcpy(raise.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(payload, &raise, sizeof raise);
    memcpy(payload + sizeof raise, "Raised!!", TITLE_BYTES);
    return monthchange_bench_fold(MONEY_FOREIGN_NOTIFY_RAISE, payload, sizeof payload);
}

uint32_t monthchange_bench_outputs(void) {
    return evtest_output_count(&monthchange_bench_kit()->bench);
}

bool monthchange_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < monthchange_bench_outputs(); index++) {
        if (!evtest_output(&monthchange_bench_kit()->bench, index, head, payload) || head->kind != kind) continue;
        if (found == nth) return true;
        found++;
    }
    return false;
}

uint32_t monthchange_bench_count(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t found = 0;
    while (monthchange_bench_output(kind, found, &head, &payload)) found++;
    return found;
}

bool monthchange_bench_raised(notify_raise *raise, char title[NOTIFY_TITLE_MAX + 1]) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(raise, 0, sizeof *raise);
    memset(title, 0, NOTIFY_TITLE_MAX + 1);
    if (monthchange_bench_count(MONEY_FOREIGN_NOTIFY_RAISE) != 1) return false;
    if (!monthchange_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload) || head.len < sizeof *raise) {
        return false;
    }
    memcpy(raise, payload, sizeof *raise);
    if (head.len != sizeof *raise + raise->title_bytes || raise->title_bytes > NOTIFY_TITLE_MAX) return false;
    memcpy(title, payload + sizeof *raise, raise->title_bytes);
    return true;
}

void monthchange_bench_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], const char *month, uint8_t closes) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    monthcheck_subject_month(subject, 0, world_day(month));
    subject[CLOSES_AT] = closes;
}
