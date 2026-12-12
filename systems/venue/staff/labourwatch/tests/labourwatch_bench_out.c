#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { TITLE_TAIL = 8, PACKED_BYTES = 64, WORD_BYTES = 4, BYTE_BITS = 8 };

static char title_text[NOTIFY_TITLE_MAX];

evtest_rc labourwatch_bench_opened(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char packed[PACKED_BYTES];
    notify_opened opened = {.kind = kind, .title_bytes = TITLE_TAIL, .night = 0, .amount_cents = 0};
    memcpy(opened.subject, subject, NOTIFY_SUBJECT_BYTES);
    memcpy(packed, &opened, sizeof opened);
    memcpy(packed + sizeof opened, "Opened!!", TITLE_TAIL);
    return labourwatch_bench_fold(VENUE_FOREIGN_NOTIFY_OPENED, packed, sizeof opened + TITLE_TAIL, false);
}

evtest_rc labourwatch_bench_rejected(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    notify_rejected rejected = {.notification = 0, .kind = kind, .reason = NOTIFY_REJECT_LIST_FULL};
    memcpy(rejected.subject, subject, NOTIFY_SUBJECT_BYTES);
    return labourwatch_bench_fold(VENUE_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, false);
}

evtest_rc bench_fold_raise(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    _Alignas(8) unsigned char packed[PACKED_BYTES];
    notify_raise raise = {.kind = kind, .title_bytes = TITLE_TAIL, .night = 0, .amount_cents = 0};
    memcpy(raise.subject, subject, NOTIFY_SUBJECT_BYTES);
    memcpy(packed, &raise, sizeof raise);
    memcpy(packed + sizeof raise, "Raised!!", TITLE_TAIL);
    return labourwatch_bench_fold(VENUE_FOREIGN_NOTIFY_RAISE, packed, sizeof raise + TITLE_TAIL, false);
}

evtest_rc bench_fold_refused(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    staff_raise_refusal refused;
    memset(&refused, 0, sizeof refused);
    refused.kind = kind;
    memcpy(refused.subject, subject, NOTIFY_SUBJECT_BYTES);
    return labourwatch_bench_fold(STAFF_RAISE_REFUSED, &refused, sizeof refused, true);
}

evtest_rc bench_open_what_was_raised(void) {
    notify_raise raise;
    core_str_t title;
    if (!labourwatch_bench_raised(&raise, &title)) return EVTEST_OK;
    return labourwatch_bench_opened(raise.kind, raise.subject);
}

bool bench_book_same(const labourwatch_raises *kept) {
    static labourwatch_raises now;
    memcpy(&now, bench_raises(), sizeof now);
    now.wake_s = kept->wake_s;
    return memcmp(kept, &now, sizeof now) == 0;
}

uint32_t labourwatch_bench_total(void) {
    return evtest_output_count(&labourwatch_bench_kit()->bench);
}

uint32_t labourwatch_bench_count(uint16_t kind) {
    uint32_t found = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < labourwatch_bench_total(); index++) {
        if (evtest_output(&labourwatch_bench_kit()->bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool labourwatch_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < labourwatch_bench_total(); index++) {
        if (!evtest_output(&labourwatch_bench_kit()->bench, index, head, payload) || head->kind != kind) continue;
        if (found == nth) return true;
        found++;
    }
    return false;
}

uint64_t bench_seq_of(uint16_t kind) {
    ev_head head;
    const unsigned char *payload = NULL;
    return labourwatch_bench_output(kind, 0, &head, &payload) ? head.seq : 0u;
}

bool labourwatch_bench_raised(notify_raise *raise, core_str_t *title) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(raise, 0, sizeof *raise);
    *title = (core_str_t){NULL, 0};
    if (labourwatch_bench_count(VENUE_FOREIGN_NOTIFY_RAISE) != 1) return false;
    if (!labourwatch_bench_output(VENUE_FOREIGN_NOTIFY_RAISE, 0, &head, &payload)) return false;
    memcpy(raise, payload, sizeof *raise);
    if (raise->title_bytes > sizeof title_text || head.len != sizeof *raise + raise->title_bytes) return false;
    memcpy(title_text, payload + sizeof *raise, raise->title_bytes);
    *title = (core_str_t){title_text, raise->title_bytes};
    return true;
}

bool labourwatch_bench_raised_about(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    notify_raise raise;
    core_str_t title;
    if (!labourwatch_bench_raised(&raise, &title)) return false;
    return raise.kind == kind && memcmp(raise.subject, subject, NOTIFY_SUBJECT_BYTES) == 0 && raise.amount_cents == 0;
}

bool bench_titled(const char *expected) {
    notify_raise raise;
    core_str_t title;
    return labourwatch_bench_raised(&raise, &title) && labourwatch_bench_is(title, expected);
}

bool labourwatch_bench_is(core_str_t value, const char *expected) {
    size_t length = strlen(expected);
    return value.len == length && (length == 0 || memcmp(value.ptr, expected, length) == 0);
}

void bench_finding(uint32_t person, const char *night, uint8_t rule, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    contracts_finding finding = {.night = labourwatch_bench_day(night), .person = person, .rule = rule};
    labourwatch_finding_subject(&finding, subject);
}

void bench_day_of(const char *day, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    labourwatch_day_subject(labourwatch_bench_day(day), subject);
}

void bench_month_of(const char *month, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    labourwatch_day_subject(labourwatch_bench_month(month), subject);
}

uint32_t bench_word(const uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t offset) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < WORD_BYTES; index++) {
        value |= (uint32_t)subject[offset + index] << (BYTE_BITS * index);
    }
    return value;
}
