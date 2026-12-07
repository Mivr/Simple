#include <string.h>

#include "systems/money/books/monthend/tests/monthend_fuzz.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

#include "lib/fmt/eutime/eutime.h"

enum {
    FILL_MONTHS = 1, FILL_MARKS = 2, FILL_CLASSES = 4, HUGE_COUNTS = 8, CLOSED_POOL = 16, SHORT_SHIFT = 5,
    POOL_FIRST = 7, KEY_MONTHS = 5, KEY_ITEMS = 9, KEY_SUBJECTS = 17, STATE_OPEN = 1, STATE_CLOSED = 2
};

static uint32_t filled(uint8_t flags, uint32_t capacity) {
    uint32_t short_by = (uint32_t)(flags >> SHORT_SHIFT) % 3u;
    if ((flags & HUGE_COUNTS) != 0u && short_by == 0u) return UINT32_MAX;
    return capacity - short_by;
}

static void month_row(monthend_month_row *row, int32_t month_day, uint32_t index) {
    memset(row, 0, sizeof *row);
    row->month_day = month_day;
    row->state = index % 3u == 0u ? STATE_OPEN : STATE_CLOSED;
    row->closes = index % 2u == 0u ? UINT8_MAX : 1u;
    row->reopens = index % 5u == 0u ? UINT8_MAX : (uint8_t)(index % 3u == 0u);
    row->closed_by = WORLD_PERSON;
    row->closed_utc = world_decided_after(month_day);
    row->figures.bank_net_cents = (int64_t)index;
}

static void fill_months(monthend_months *state, uint8_t flags) {
    uint32_t count = filled(flags, MONTHEND_MONTHS_CAP);
    uint32_t rows = count < MONTHEND_MONTHS_CAP ? count : MONTHEND_MONTHS_CAP;
    int32_t month_day = fuzz_pool_month(POOL_FIRST);
    for (uint32_t index = 0; index < rows; index++) {
        month_row(&state->months[index], month_day, index);
        month_day = eutime_month_next(month_day);
    }
    state->n_months = count;
}

static void fill_marks(monthend_months *state, uint8_t flags) {
    uint32_t count = filled(flags, MONTHEND_MARKS_CAP);
    uint32_t rows = count < MONTHEND_MARKS_CAP ? count : MONTHEND_MARKS_CAP;
    for (uint32_t index = 0; index < rows; index++) {
        monthend_mark_row *row = &state->marks[index];
        uint32_t rest = index / KEY_MONTHS;
        row->month_day = fuzz_pool_month(index % KEY_MONTHS);
        row->item = (uint8_t)(1u + rest % KEY_ITEMS);
        row->subject = (uint8_t)(rest / KEY_ITEMS % KEY_SUBJECTS);
        row->report = (uint8_t)(rest / (KEY_ITEMS * KEY_SUBJECTS));
        row->action = (uint8_t)(1u + index % 3u);
        row->person = WORLD_PERSON;
        row->decided_utc = (int64_t)index;
        memcpy(row->note, "Counted twice", 13);
    }
    state->n_marks = count;
}

static void fill_classes(monthend_months *state, uint8_t flags) {
    uint32_t count = filled(flags, MONTHEND_CLASSES_CAP);
    uint32_t rows = count < MONTHEND_CLASSES_CAP ? count : MONTHEND_CLASSES_CAP;
    for (uint32_t index = 0; index < rows; index++) {
        monthend_class_row *row = &state->classes[index];
        world_eik_of(index * 2u, row->eik);
        row->supplier_class = (uint8_t)(1u + index % 9u);
        row->person = WORLD_PERSON;
    }
    state->n_classes = count;
}

static void close_pool(monthend_months *state) {
    for (uint32_t index = 0; index < 3u; index++) {
        month_row(&state->months[index], fuzz_pool_month(index + 1u), index + 1u);
        state->months[index].state = STATE_CLOSED;
    }
    state->months[1].closes = UINT8_MAX;
    state->months[1].reopens = UINT8_MAX;
    state->n_months = 3;
}

void monthend_fuzz_preset(uint8_t flags, monthend_months *state) {
    memset(state, 0, sizeof *state);
    if ((flags & FILL_MONTHS) != 0u) fill_months(state, flags);
    if ((flags & FILL_MONTHS) == 0u && (flags & CLOSED_POOL) != 0u) close_pool(state);
    if ((flags & FILL_MARKS) != 0u) fill_marks(state, flags);
    if ((flags & FILL_CLASSES) != 0u) fill_classes(state, flags);
    if ((flags & HUGE_COUNTS) != 0u) state->n_rejected = UINT32_MAX - 1u;
}
