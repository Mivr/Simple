#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_KINDS = 9, OPS = 14, STORED_FIRST_MAX = 24, OPS_MAX = 96, FULL_FROM = 216, HUGE_FROM = 240 };

static model_book model;

static void subject_of(fuzz_cursor *cursor, uint16_t kind, uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint8_t shape = monthcheck_fuzz_byte(cursor);
    int32_t month = monthcheck_fuzz_month(cursor);
    uint32_t bits = (uint32_t)month;
    uint32_t start = kind <= BOOKS_NOTIFY_FISCAL_MISSING ? 1u : 0u;
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    if (shape >= 240u) {
        fuzz_bytes(cursor, subject, BOOKS_SUBJECT_BYTES);
        return;
    }
    subject[0] = (uint8_t)(shape % 18u);
    for (uint32_t index = 0; index < sizeof bits; index++) subject[start + index] = (uint8_t)(bits >> (8u * index));
    if (kind == BOOKS_NOTIFY_CLOSED_CHANGED) subject[4] = (uint8_t)(shape % 3u);
}

static uint16_t kind_of(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    if (pick < 250u) return (uint16_t)(BOOKS_NOTIFY_STATEMENT_MISSING + pick % 5u);
    return (uint16_t)(BOOKS_NOTIFY_STATEMENT_MISSING - 1u + pick % 8u);
}

static void compare_book(void) {
    const monthcheck_raises *live = &world_now()->mine.raises;
    uint32_t bits = 0;
    monthcheck_fuzz_require(live->n_ignored == model.ignored && live->n_pending_full == model.full);
    for (uint32_t slot = 0; slot < MODEL_SLOTS; slot++) {
        monthcheck_pending expected;
        memset(&expected, 0, sizeof expected);
        expected.seq = model.slots[slot].seq;
        expected.kind = model.slots[slot].kind;
        expected.used = model.slots[slot].used;
        memcpy(expected.subject, model.slots[slot].subject, BOOKS_SUBJECT_BYTES);
        monthcheck_fuzz_require(memcmp(&expected, &live->pending[slot], sizeof expected) == 0);
    }
    for (uint32_t word = 0; word < MONTHCHECK_RAISED_WORDS; word++) {
        for (uint64_t value = live->raised[word]; value != 0u; value &= value - 1u) bits++;
    }
    monthcheck_fuzz_require(bits == model.raised_count);
    for (uint32_t index = 0; index < model.raised_count; index++) {
        monthcheck_fuzz_require(monthcheck_raised(live, model.raised[index].kind, model.raised[index].subject));
    }
}

static void fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    notify_raise raise = {.kind = kind, .title_bytes = 0, .night = 0, .amount_cents = 0};
    uint64_t seq = world_now()->next_seq;
    memcpy(raise.subject, subject, BOOKS_SUBJECT_BYTES);
    (void)world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_RAISE, &raise, sizeof raise);
    model_raise(&model, seq, kind, subject);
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
        (void)world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_OPENED, &opened, sizeof opened);
        monthcheck_model_opened(&model, kind, subject);
        return;
    }
    if (pick == 1u) (void)world_fold(WORLD_TO_MINE, MONTHCHECK_SLOT_NOTIFY_REJECTED, &rejected, sizeof rejected);
    if (pick == 2u) (void)world_fold(WORLD_TO_MINE, BOOKS_RAISE_REFUSED, &refused, sizeof refused);
    model_release(&model, kind, subject);
}

static void raise_fold(fuzz_cursor *cursor) {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint8_t pick = monthcheck_fuzz_byte(cursor) % 4u;
    uint16_t kind = kind_of(cursor);
    const model_slot *held = &model.slots[monthcheck_fuzz_byte(cursor) % MODEL_SLOTS];
    subject_of(cursor, kind, subject);
    if (pick != 3u && held->used != 0u && monthcheck_fuzz_byte(cursor) < 192u) {
        kind = held->kind;
        memcpy(subject, held->subject, BOOKS_SUBJECT_BYTES);
    }
    if (pick == 3u) {
        fold_raise(kind, subject);
        return;
    }
    fold_answer(pick, kind, subject);
}

static void tick(fuzz_cursor *cursor) {
    const world_output *output;
    notify_raise raise;
    bool room = model_has_room(&model);
    uint32_t count;
    monthcheck_fuzz_time(cursor);
    count = world_send(BOOKS_CLOCK_TICK, &(clock_tick){.missed = 0, .reserved = 0}, sizeof(clock_tick));
    monthcheck_fuzz_require(count <= 1u && (room || count == 0u));
    if (count == 0u) return;
    output = world_output_at(0);
    monthcheck_fuzz_require(output->kind == MONTHCHECK_SLOT_NOTIFY_RAISE && output->length >= sizeof raise);
    memcpy(&raise, output->bytes, sizeof raise);
    monthcheck_fuzz_require(output->length == sizeof raise + raise.title_bytes && raise.title_bytes <= NOTIFY_TITLE_MAX);
    monthcheck_fuzz_require(model_books_kind(raise.kind) && model_free_pair(&model, raise.kind, raise.subject));
    fold_raise(raise.kind, raise.subject);
}

static void refusal(fuzz_cursor *cursor) {
    ev_step_refused event = {.at_seq = 40, .reason = EV_REFUSED_UNDECLARED_EMIT, .kind = 9, .emit_kind = 9};
    const model_slot *held = &model.slots[monthcheck_fuzz_byte(cursor) % MODEL_SLOTS];
    const model_slot *expected;
    books_raise_refused refused;
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    event.origin_seq = pick < 200u ? held->seq : monthcheck_fuzz_word(cursor);
    event.origin_system = pick % 16u == 0u ? (uint16_t)(MODEL_SYSTEM + 1u) : MODEL_SYSTEM;
    expected = event.origin_seq == 0u || event.origin_system != MODEL_SYSTEM ? NULL
                                                                              : model_slot_by_seq(&model, event.origin_seq);
    if (world_send(EV_KIND_STEP_REFUSED, &event, sizeof event) == 0u) {
        monthcheck_fuzz_require(expected == NULL);
        return;
    }
    monthcheck_fuzz_require(expected != NULL && world_output_at(0)->kind == BOOKS_RAISE_REFUSED);
    monthcheck_fuzz_require(world_output_at(1) == NULL && world_output_at(0)->length == sizeof refused);
    memcpy(&refused, world_output_at(0)->bytes, sizeof refused);
    monthcheck_fuzz_require(refused.kind == expected->kind && memcmp(refused.subject, expected->subject, BOOKS_SUBJECT_BYTES) == 0);
    fold_answer(2, refused.kind, refused.subject);
}

static void probe(fuzz_cursor *cursor) {
    monthcheck_inputs inputs = monthcheck_world_inputs();
    monthcheck_list list;
    books_month_figures figures;
    int32_t month = monthcheck_fuzz_month(cursor);
    int32_t today = fuzz_day(cursor);
    if (monthcheck_check(&inputs, month, today, &list)) {
        for (uint32_t index = 0; index < MONTHCHECK_ITEMS; index++) {
            monthcheck_fuzz_require(list.items[index].state >= MONTHCHECK_DONE && list.items[index].state <= MONTHCHECK_BEFORE_BOOKS);
        }
        monthcheck_fuzz_require(list.month_day == month && list.ready <= 1u && list.closed <= 1u);
    }
    (void)monthcheck_figures(&inputs, month, &figures);
}

static void run_op(fuzz_cursor *cursor, uint8_t operation) {
    if (operation < STORED_KINDS) monthcheck_stored_fold(cursor, operation);
    if (operation == STORED_KINDS) raise_fold(cursor);
    if (operation == STORED_KINDS + 1u) tick(cursor);
    if (operation == STORED_KINDS + 2u) refusal(cursor);
    if (operation == STORED_KINDS + 3u) close_request(cursor);
    if (operation == STORED_KINDS + 4u) probe(cursor);
    compare_book();
}

static void fill_months(void) {
    monthend_months *months = &world_now()->monthend.months;
    int32_t month_day = MODEL_FIRST_DAY;
    for (uint32_t row = 0; row < MODEL_MONTH_ROWS; row++) {
        months->months[row] = (monthend_month_row){.month_day = month_day, .state = MONTHEND_STATE_OPEN};
        month_day = eutime_month_next(month_day);
    }
    months->n_months = MODEL_MONTH_ROWS;
}

static void huge_counts(void) {
    bankbook_book *bank = &world_now()->bankbook.book;
    bank->n_accounts = UINT32_MAX;
    bank->n_statements = UINT32_MAX;
    bank->n_lines = UINT32_MAX;
    bank->n_closed = UINT32_MAX;
    world_now()->monthend.months.n_marks = UINT32_MAX;
    world_now()->monthend.months.n_classes = UINT32_MAX;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {.data = data, .size = size, .position = 0};
    uint8_t start = monthcheck_fuzz_byte(&cursor);
    uint8_t stored_first = start % STORED_FIRST_MAX;
    world_use(WORLD_FIRST);
    if (start / STORED_FIRST_MAX % 2u == 0u) world_reset();
    if (start / STORED_FIRST_MAX % 2u == 1u) monthcheck_fuzz_require(world_clean_month());
    if (start >= FULL_FROM) fill_months();
    if (monthcheck_fuzz_byte(&cursor) >= HUGE_FROM) huge_counts();
    monthcheck_model_reset(&model);
    for (uint8_t count = 0; count < stored_first && cursor.position < size; count++) {
        run_op(&cursor, monthcheck_fuzz_byte(&cursor) % STORED_KINDS);
    }
    for (uint32_t count = 0; count < OPS_MAX && cursor.position < size; count++) run_op(&cursor, monthcheck_fuzz_byte(&cursor) % OPS);
    return 0;
}
