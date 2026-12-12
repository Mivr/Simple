#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthchange/tests/monthchange_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    STORED_KINDS = 9,
    OPS = 15,
    STORED_FIRST_MAX = 24,
    OPS_MAX = 96,
    HUGE_FROM = 240,
    HOUR_S = 3600,
    MICROS = 1000000,
    TITLE_BYTES = 28,
    CLOSES_AT = 4
};

static const int64_t december_noon_s = 1796119200;
static const int64_t odd_times_us[] = {INT64_MIN, 0, 999999, -1000000, 9000000000000000000};

static const uint16_t other_kinds[] = {BOOKS_NOTIFY_STATEMENT_MISSING - 1u, BOOKS_NOTIFY_STATEMENT_MISSING,
                                       BOOKS_NOTIFY_FISCAL_MISSING,          BOOKS_NOTIFY_UNMATCHED,
                                       BOOKS_NOTIFY_MONTH_OPEN,              BOOKS_NOTIFY_CLOSED_CHANGED,
                                       BOOKS_NOTIFY_CLOSED_CHANGED + 1u,     UINT16_MAX};
static const uint8_t closes_of[] = {0, 1, 2, UINT8_MAX};

static const char *const months[] = {"2026-09-01", "2026-10-01", "2026-11-01", "2026-12-01"};
static const char *const decided[] = {"2026-10-09", "2026-11-09", "2026-12-09", "2027-01-09"};

static change_model model;
static bool stale;
static bool journal_full;

static int64_t time_of(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    if (pick >= 250u) return odd_times_us[pick % (sizeof odd_times_us / sizeof odd_times_us[0])];
    return (december_noon_s + (int64_t)pick * 7 * HOUR_S + monthcheck_fuzz_byte(cursor)) * MICROS;
}

static bool fresh_world(void) {
    evtest_rc preset = stale ? monthchange_bench_preset_world() : EVTEST_OK;
    monthcheck_fuzz_require(preset == EVTEST_OK || preset == EVTEST_MEMORY);
    journal_full = preset == EVTEST_MEMORY;
    stale = journal_full;
    return !journal_full;
}

static uint16_t kind_of(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    if (pick < 224u) return BOOKS_NOTIFY_CLOSED_CHANGED;
    return other_kinds[pick % (sizeof other_kinds / sizeof other_kinds[0])];
}

static void subject_of(fuzz_cursor *cursor, uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint8_t shape = monthcheck_fuzz_byte(cursor);
    int32_t month = monthcheck_fuzz_month(cursor);
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    if (shape >= 240u) {
        fuzz_bytes(cursor, subject, BOOKS_SUBJECT_BYTES);
        return;
    }
    monthcheck_subject_month(subject, 0, month);
    subject[CLOSES_AT] = closes_of[shape % sizeof closes_of];
}

static void held_subject(fuzz_cursor *cursor, uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    const change_slot *held = &model.slots[monthcheck_fuzz_byte(cursor) % MONTHCHANGE_PENDING_CAP];
    if (held->used == 0u || monthcheck_fuzz_byte(cursor) >= 192u) return;
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    monthcheck_subject_month(subject, 0, held->pair.month);
    subject[CLOSES_AT] = held->pair.closes;
}

static void fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_raise raise = {.kind = kind, .title_bytes = 0, .night = 0, .amount_cents = 0};
    uint64_t seq = evtest_next_seq(&monthchange_bench_kit()->bench);
    memcpy(raise.subject, subject, BOOKS_SUBJECT_BYTES);
    monthcheck_fuzz_require(monthchange_bench_fold(MONEY_FOREIGN_NOTIFY_RAISE, &raise, sizeof raise) == EVTEST_OK);
    change_model_raise(&model, seq, kind, subject);
}

static void fold_answer(uint8_t pick, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_opened opened = {.kind = kind, .title_bytes = 0, .night = 0, .amount_cents = 0};
    notify_rejected rejected = {.notification = 1, .kind = kind, .reason = 1, .reserved = 0};
    books_raise_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.kind = kind;
    memcpy(refused.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(opened.subject, subject, BOOKS_SUBJECT_BYTES);
    memcpy(rejected.subject, subject, BOOKS_SUBJECT_BYTES);
    if (pick == 0u) {
        monthcheck_fuzz_require(monthchange_bench_fold(MONEY_FOREIGN_NOTIFY_OPENED, &opened, sizeof opened) == EVTEST_OK);
        change_model_opened(&model, kind, subject);
        return;
    }
    if (pick == 1u) monthcheck_fuzz_require(monthchange_bench_fold(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected) == EVTEST_OK);
    if (pick == 2u) monthcheck_fuzz_require(monthchange_bench_fold(BOOKS_RAISE_REFUSED, &refused, sizeof refused) == EVTEST_OK);
    change_model_release(&model, kind, subject);
}

static void raise_fold(fuzz_cursor *cursor) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint8_t pick = monthcheck_fuzz_byte(cursor) % 4u;
    uint16_t kind = kind_of(cursor);
    subject_of(cursor, subject);
    if (pick != 3u) held_subject(cursor, subject);
    if (pick == 3u) {
        fold_raise(kind, subject);
        return;
    }
    fold_answer(pick, kind, subject);
}

static bool in_window(int32_t month, int64_t time_us) {
    int32_t today = eutime_local_day(time_us / MICROS, MONTHCHECK_UTC_OFFSET_S);
    int32_t current = eutime_month_first(today);
    int32_t next = eutime_month_next(month);
    return next <= current && eutime_month_next(eutime_month_next(next)) >= current;
}

static void check_raise(const notify_raise *raise, int64_t time_us) {
    change_pair pair;
    const monthend_month_row *row;
    monthcheck_fuzz_require(raise->kind == BOOKS_NOTIFY_CLOSED_CHANGED && raise->title_bytes == TITLE_BYTES);
    monthcheck_fuzz_require(change_subject_valid(raise->subject, &pair) && change_model_free(&model, pair));
    monthcheck_fuzz_require(in_window(pair.month, time_us));
    row = monthend_month_of(&world_now()->monthend.months, pair.month);
    monthcheck_fuzz_require(row != NULL && row->state == MONTHEND_STATE_CLOSED && row->closes == pair.closes);
}

static void tick(fuzz_cursor *cursor) {
    clock_tick event = {.missed = 0, .reserved = 0};
    int64_t time_us = time_of(cursor);
    clockwake_need need;
    ev_head head;
    const unsigned char *payload = NULL;
    notify_raise raise;
    if (!fresh_world()) return;
    need = monthchange_bench_need(time_us);
    monthcheck_fuzz_require(monthchange_bench_step(BOOKS_CLOCK_TICK, &event, sizeof event, time_us) == EVTEST_OK);
    monthcheck_fuzz_require(monthchange_bench_count(MONEY_FOREIGN_NOTIFY_RAISE) <= 1u);
    if (!monthchange_bench_output(MONEY_FOREIGN_NOTIFY_RAISE, 0, &head, &payload)) {
        monthcheck_fuzz_require(need.seconds != 1u || need.data_time);
        return;
    }
    monthcheck_fuzz_require(need.seconds == 1u && !need.data_time && change_model_room(&model));
    monthcheck_fuzz_require(head.len == sizeof raise + TITLE_BYTES);
    memcpy(&raise, payload, sizeof raise);
    check_raise(&raise, time_us);
    change_model_raise(&model, head.seq, raise.kind, raise.subject);
}

static void refusal(fuzz_cursor *cursor) {
    const change_slot *held = &model.slots[monthcheck_fuzz_byte(cursor) % MONTHCHANGE_PENDING_CAP];
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    uint64_t seq = pick < 200u ? held->seq : monthcheck_fuzz_word(cursor);
    uint16_t system = pick % 16u == 0u ? BENCH_OTHER_SYSTEM : BENCH_SYSTEM;
    const change_slot *expected = seq == 0u || system != BENCH_SYSTEM ? NULL : change_model_by_seq(&model, seq);
    ev_head head;
    const unsigned char *payload = NULL;
    books_raise_refused refused;
    if (!fresh_world()) return;
    monthcheck_fuzz_require(monthchange_bench_refusal(seq, system) == EVTEST_OK);
    if (!monthchange_bench_output(BOOKS_RAISE_REFUSED, 0, &head, &payload)) {
        monthcheck_fuzz_require(expected == NULL);
        return;
    }
    monthcheck_fuzz_require(expected != NULL && head.len == sizeof refused);
    memcpy(&refused, payload, sizeof refused);
    monthcheck_fuzz_require(refused.kind == BOOKS_NOTIFY_CLOSED_CHANGED);
    change_model_release(&model, refused.kind, refused.subject);
}

static void answered(fuzz_cursor *cursor) {
    books_answered answer;
    memset(&answer, 0, sizeof answer);
    answer.call.ticket.caller = CALL_CALLER_PERSON;
    answer.call.address.system = 1;
    answer.call.address.slot = 1;
    answer.outcome = BOOKS_OUTCOME_READ;
    if (!fresh_world()) return;
    monthcheck_fuzz_require(monthchange_bench_step(BOOKS_ANSWERED_STATUS, &answer, sizeof answer, time_of(cursor)) == EVTEST_OK);
}

static void started(fuzz_cursor *cursor) {
    if (!fresh_world()) return;
    monthcheck_fuzz_require(monthchange_bench_start(time_of(cursor)) == EVTEST_OK);
}

static void closing(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    uint32_t index = pick % (sizeof months / sizeof months[0]);
    int64_t decided_s = world_utc(decided[index], WORLD_NOON) + monthcheck_fuzz_byte(cursor);
    if (pick < 192u) (void)world_close(months[index], decided_s);
    if (pick >= 192u) (void)world_reopen(months[index], decided_s);
}

static void run_op(fuzz_cursor *cursor, uint8_t operation) {
    if (operation < STORED_KINDS) monthcheck_stored_fold(cursor, operation);
    stale = stale || operation < STORED_KINDS;
    if (operation == STORED_KINDS) raise_fold(cursor);
    if (operation == STORED_KINDS + 1u) tick(cursor);
    if (operation == STORED_KINDS + 2u) refusal(cursor);
    if (operation == STORED_KINDS + 3u) answered(cursor);
    if (operation == STORED_KINDS + 4u) started(cursor);
    if (operation == STORED_KINDS + 5u) closing(cursor);
    stale = stale || operation == STORED_KINDS + 5u;
    change_model_compare(&model, monthchange_bench_raises());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {.data = data, .size = size, .position = 0};
    uint8_t start = monthcheck_fuzz_byte(&cursor);
    uint8_t stored_first = start % STORED_FIRST_MAX;
    world_use(WORLD_FIRST);
    if (start / STORED_FIRST_MAX % 2u == 0u) world_reset();
    if (start / STORED_FIRST_MAX % 2u == 1u) monthcheck_fuzz_require(world_clean_month());
    monthcheck_fuzz_require(monthchange_bench_open());
    change_model_reset(&model);
    stale = true;
    journal_full = false;
    for (uint8_t count = 0; count < stored_first && cursor.position < size; count++) {
        run_op(&cursor, monthcheck_fuzz_byte(&cursor) % STORED_KINDS);
    }
    for (uint32_t count = 0; count < OPS_MAX && cursor.position < size && !journal_full; count++) run_op(&cursor, monthcheck_fuzz_byte(&cursor) % OPS);
    return 0;
}
