#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { SUBJECT_NUMBER_BYTES = 4 };

static char title_text[NOTIFY_TITLE_MAX];

evtest_rc bench_opened(uint16_t kind, uint32_t subject) {
    unsigned char payload[sizeof(notify_opened) + 8];
    notify_opened opened = {.kind = kind, .title_bytes = 8, .night = 0, .amount_cents = 1};
    memcpy(opened.subject, &subject, SUBJECT_NUMBER_BYTES);
    memcpy(payload, &opened, sizeof opened);
    memcpy(payload + sizeof opened, "Opened!!", 8);
    return payreq_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, payload, sizeof payload, false);
}

evtest_rc payreq_bench_rejected(uint16_t kind, uint32_t subject) {
    notify_rejected rejected = {.notification = 0, .kind = kind, .reason = 9};
    memcpy(rejected.subject, &subject, SUBJECT_NUMBER_BYTES);
    return payreq_bench_fold(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, false);
}

evtest_rc payreq_bench_fold_raise(uint16_t kind, uint32_t subject) {
    unsigned char payload[sizeof(notify_raise) + 8];
    notify_raise raise = {.kind = kind, .title_bytes = 8, .night = 0, .amount_cents = 1};
    memcpy(raise.subject, &subject, SUBJECT_NUMBER_BYTES);
    memcpy(payload, &raise, sizeof raise);
    memcpy(payload + sizeof raise, "Raised!!", 8);
    return payreq_bench_fold(MONEY_FOREIGN_NOTIFY_RAISE, payload, sizeof payload, false);
}

uint32_t payreq_bench_count(uint16_t kind) {
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&payreq_bench_kit()->bench); index++) {
        if (evtest_output(&payreq_bench_kit()->bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool payreq_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&payreq_bench_kit()->bench); index++) {
        if (!evtest_output(&payreq_bench_kit()->bench, index, head, payload) || head->kind != kind) continue;
        if (found == nth) return true;
        found++;
    }
    return false;
}

uint64_t payreq_bench_seq_of(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    return payreq_bench_output(kind, 0, &head, &payload) ? head.seq : 0u;
}

bool payreq_bench_answered(bank_answered_requests *answered) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(answered, 0, sizeof *answered);
    if (payreq_bench_count(BANK_ANSWERED_REQUESTS) != 1 || !payreq_bench_output(BANK_ANSWERED_REQUESTS, 0, &head, &payload)) {
        return false;
    }
    memcpy(answered, payload, sizeof *answered);
    return true;
}

bool payreq_bench_refused_with(uint8_t reason) {
    bank_answered_requests answered;
    bank_payreq_rejected rejected;
    ev_head head;
    const unsigned char *payload = NULL;
    if (payreq_bench_count(BANK_PAYREQ_ADDED) != 0 || !payreq_bench_output(BANK_PAYREQ_REJECTED, 0, &head, &payload)) return false;
    memcpy(&rejected, payload, sizeof rejected);
    if (rejected.reason != reason || !payreq_bench_answered(&answered)) return false;
    return answered.outcome == BANK_OUTCOME_REFUSED && answered.module_reason == reason;
}

bool bench_added_as(uint32_t request) {
    bank_answered_requests answered;
    bank_payreq_added added;
    ev_head head;
    const unsigned char *payload = NULL;
    if (payreq_bench_count(BANK_PAYREQ_REJECTED) != 0 || !payreq_bench_output(BANK_PAYREQ_ADDED, 0, &head, &payload)) return false;
    memcpy(&added, payload, sizeof added);
    if (added.request != request || !payreq_bench_answered(&answered)) return false;
    return answered.outcome == BANK_OUTCOME_DONE && answered.request == request;
}

bool bench_raised(notify_raise *raise, core_str_t *title) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(raise, 0, sizeof *raise);
    *title = (core_str_t){NULL, 0};
    if (payreq_bench_count(MONEY_FOREIGN_NOTIFY_RAISE) != 1) return false;
    if (!payreq_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload)) return false;
    memcpy(raise, payload, sizeof *raise);
    if (raise->title_bytes > sizeof title_text || head.len != sizeof *raise + raise->title_bytes) return false;
    memcpy(title_text, payload + sizeof *raise, raise->title_bytes);
    *title = (core_str_t){title_text, raise->title_bytes};
    return true;
}

bool payreq_bench_raised_about(uint16_t kind, uint32_t subject) {
    notify_raise raise;
    core_str_t title;
    uint8_t expected[NOTIFY_SUBJECT_BYTES] = {0};
    memcpy(expected, &subject, SUBJECT_NUMBER_BYTES);
    if (!bench_raised(&raise, &title)) return false;
    return raise.kind == kind && memcmp(raise.subject, expected, sizeof expected) == 0;
}

bool payreq_bench_titled(const char *expected) {
    notify_raise raise;
    core_str_t title;
    return bench_raised(&raise, &title) && payreq_bench_is(title, expected);
}

bool payreq_bench_is(core_str_t value, const char *expected) {
    size_t length = strlen(expected);
    return value.len == length && (length == 0 || memcmp(value.ptr, expected, length) == 0);
}

bool bench_book_same(const payreq_raises *kept) {
    static payreq_raises now;
    memcpy(&now, payreq_bench_raises(), sizeof now);
    now.wake_s = kept->wake_s;
    return memcmp(kept, &now, sizeof now) == 0;
}
