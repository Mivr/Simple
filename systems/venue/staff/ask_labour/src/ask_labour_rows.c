#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

enum { ASK_LABOUR_FIRST_BYTES = 4, ASK_LABOUR_BITS_PER_BYTE = 8 };

typedef struct ask_labour_collect {
    const ask_labour_run *run;
    ask_labour_rows *rows;
    int32_t month;
    int32_t next_month;
    int64_t from_utc;
    int64_t to_utc;
} ask_labour_collect;

static uint32_t ask_labour_first_bytes(const uint8_t *identity) {
    uint32_t value = 0;
    for (int index = 0; index < ASK_LABOUR_FIRST_BYTES; index++) {
        value |= (uint32_t)identity[index] << (ASK_LABOUR_BITS_PER_BYTE * index);
    }
    return value;
}

static uint32_t ask_labour_byte_order(uint32_t first) {
    uint32_t key = 0;
    for (int index = 0; index < ASK_LABOUR_FIRST_BYTES; index++) {
        key = (key << ASK_LABOUR_BITS_PER_BYTE) | ((first >> (ASK_LABOUR_BITS_PER_BYTE * index)) & 0xFFu);
    }
    return key;
}

static bool ask_labour_row_before(const staff_schedule_row *left, const staff_schedule_row *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return ask_labour_byte_order(left->event_first) < ask_labour_byte_order(right->event_first);
}

static void ask_labour_insert(ask_labour_rows *rows, const staff_schedule_row *row) {
    uint32_t place = rows->count;
    while (place > 0u && ask_labour_row_before(row, &rows->rows[place - 1u])) {
        rows->rows[place] = rows->rows[place - 1u];
        place--;
    }
    rows->rows[place] = *row;
    rows->count++;
}

static void ask_labour_take_shift(const ask_labour_collect *collect, const shifts_shift *shift,
                                  const shifts_event *event, int32_t night) {
    staff_schedule_row row;
    if (shift->person == 0u || shift->start_utc < collect->from_utc || shift->start_utc >= collect->to_utc) return;
    if (!contracts_declared(collect->run->book, shift->person, night)) return;
    if (collect->rows->count >= ASK_LABOUR_ROWS_CAP) {
        collect->rows->full = true;
        return;
    }
    memset(&row, 0, sizeof row);
    row.start_utc = shift->start_utc;
    row.end_utc = shift->end_utc;
    row.person = shift->person;
    row.position = shift->position;
    row.slot = shift->slot;
    row.event_first = ask_labour_first_bytes(event->identity);
    ask_labour_insert(collect->rows, &row);
}

static void ask_labour_take_entry(const ask_labour_collect *collect, const shifts_entry *entry) {
    const ask_labour_run *run = collect->run;
    shifts_event event;
    size_t count = 0;
    int32_t night = 0;
    if (entry->state == SHIFTS_ENTRY_FREE || !shifts_event_of(&run->state, entry->identity, &event)) return;
    if (event.state == SHIFTS_STATE_ORPHAN) return;
    night = eutime_night(event.start_utc, CONTRACTS_UTC_OFFSET_S);
    if (night < collect->month || night >= collect->next_month) return;
    count = shifts_view(run->state.roster, &event, collect->rows->view, SHIFTS_PER_EVENT);
    for (size_t index = 0; index < count && index < SHIFTS_PER_EVENT; index++) {
        ask_labour_take_shift(collect, &collect->rows->view[index], &event, night);
    }
}

void ask_labour_collect_rows(const ask_labour_run *run, int32_t month, ask_labour_rows *rows) {
    ask_labour_collect collect = {.run = run, .rows = rows, .month = month, .next_month = eutime_month_next(month)};
    collect.from_utc = eutime_night_start_utc(month - 1, CONTRACTS_UTC_OFFSET_S);
    collect.to_utc = eutime_night_start_utc(collect.next_month + 1, CONTRACTS_UTC_OFFSET_S);
    rows->count = 0;
    rows->full = false;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP && !rows->full; index++) {
        ask_labour_take_entry(&collect, &run->state.roster->event[index]);
    }
}
