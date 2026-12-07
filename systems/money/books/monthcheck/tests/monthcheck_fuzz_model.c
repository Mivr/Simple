#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_fuzz.h"

enum { MONTH_BYTES = 4, CLOSES_AT = 4, BYTE_BITS = 8, MICROS = 1000000, LOCAL_OFFSET_S = 7200 };

static const model_slot empty_slot;

void monthcheck_model_reset(model_book *book) {
    memset(book, 0, sizeof *book);
}

bool model_books_kind(uint16_t kind) {
    return kind >= BOOKS_NOTIFY_STATEMENT_MISSING && kind <= BOOKS_NOTIFY_CLOSED_CHANGED;
}

static bool zero_after(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t from) {
    for (uint32_t index = from; index < BOOKS_SUBJECT_BYTES; index++) {
        if (subject[index] != 0u) return false;
    }
    return true;
}

static bool month_in(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t offset) {
    uint32_t bits = 0;
    int32_t day;
    for (uint32_t index = 0; index < MONTH_BYTES; index++) bits |= (uint32_t)subject[offset + index] << (BYTE_BITS * index);
    day = (int32_t)bits;
    return day >= MODEL_FIRST_DAY && day <= MODEL_LAST_DAY && eutime_month_first(day) == day;
}

static bool numbered(const uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t most) {
    return subject[0] >= 1u && subject[0] <= most && month_in(subject, 1) && zero_after(subject, 1 + MONTH_BYTES);
}

bool model_pair_valid(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    if (kind == BOOKS_NOTIFY_STATEMENT_MISSING) return numbered(subject, BOOKS_ACCOUNTS_MAX);
    if (kind == BOOKS_NOTIFY_FISCAL_MISSING) return numbered(subject, BOOKS_DEVICES_MAX);
    if (kind == BOOKS_NOTIFY_UNMATCHED || kind == BOOKS_NOTIFY_MONTH_OPEN) {
        return month_in(subject, 0) && zero_after(subject, CLOSES_AT);
    }
    if (kind == BOOKS_NOTIFY_CLOSED_CHANGED) return month_in(subject, 0) && zero_after(subject, CLOSES_AT + 1);
    return false;
}

static bool counted(model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    if (!model_books_kind(kind)) return false;
    if (model_pair_valid(kind, subject)) return true;
    if (book->ignored < UINT32_MAX) book->ignored++;
    return false;
}

static uint32_t slot_of(const model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    for (uint32_t slot = 0; slot < MODEL_SLOTS; slot++) {
        const model_slot *held = &book->slots[slot];
        if (held->used != 0u && held->kind == kind && memcmp(held->subject, subject, BOOKS_SUBJECT_BYTES) == 0) {
            return slot;
        }
    }
    return MODEL_SLOTS;
}

static uint32_t free_slot(const model_book *book) {
    for (uint32_t slot = 0; slot < MODEL_SLOTS; slot++) {
        if (book->slots[slot].used == 0u) return slot;
    }
    return MODEL_SLOTS;
}

void model_raise(model_book *book, uint64_t seq, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint32_t slot;
    if (!counted(book, kind, subject)) return;
    slot = slot_of(book, kind, subject);
    if (slot == MODEL_SLOTS) slot = free_slot(book);
    if (slot == MODEL_SLOTS) {
        if (book->full < UINT32_MAX) book->full++;
        return;
    }
    book->slots[slot] = (model_slot){.seq = seq, .kind = kind, .used = 1};
    memcpy(book->slots[slot].subject, subject, BOOKS_SUBJECT_BYTES);
}

static bool raised(const model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    for (uint32_t index = 0; index < book->raised_count; index++) {
        const model_pair *pair = &book->raised[index];
        if (pair->kind == kind && memcmp(pair->subject, subject, BOOKS_SUBJECT_BYTES) == 0) return true;
    }
    return false;
}

void model_release(model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    uint32_t slot;
    if (!counted(book, kind, subject)) return;
    slot = slot_of(book, kind, subject);
    if (slot != MODEL_SLOTS) book->slots[slot] = empty_slot;
}

void monthcheck_model_opened(model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    if (!model_books_kind(kind) || !model_pair_valid(kind, subject)) {
        model_release(book, kind, subject);
        return;
    }
    if (!raised(book, kind, subject)) {
        monthcheck_fuzz_require(book->raised_count < MODEL_RAISED_MAX);
        book->raised[book->raised_count].kind = kind;
        memcpy(book->raised[book->raised_count].subject, subject, BOOKS_SUBJECT_BYTES);
        book->raised_count++;
    }
    model_release(book, kind, subject);
}

const model_slot *model_slot_by_seq(const model_book *book, uint64_t seq) {
    for (uint32_t slot = 0; slot < MODEL_SLOTS; slot++) {
        const model_slot *held = &book->slots[slot];
        if (held->used != 0u && held->seq == seq && model_pair_valid(held->kind, held->subject)) return held;
    }
    return NULL;
}

bool model_free_pair(const model_book *book, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]) {
    return model_pair_valid(kind, subject) && !raised(book, kind, subject) && slot_of(book, kind, subject) == MODEL_SLOTS;
}

bool model_has_room(const model_book *book) {
    return free_slot(book) != MODEL_SLOTS;
}

int64_t monthcheck_model_seconds(int64_t time_us) {
    if (time_us == INT64_MIN || time_us < MICROS) return 0;
    return time_us / MICROS;
}

bool monthcheck_model_call_holds(const call_request *call) {
    const call_ticket *ticket = &call->ticket;
    bool ticket_holds = ticket->tool <= CALL_TOOL_MAX && ticket->reserved == 0u &&
                        ticket->caller >= CALL_CALLER_PERSON && ticket->caller <= CALL_CALLER_LOGGED;
    bool address_holds = call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX &&
                         call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
    return ticket_holds && address_holds && call->args_bytes <= CALL_ARGS_MAX;
}

static const monthend_month_row *row_of(const monthend_months *months, int32_t month_day) {
    uint32_t rows = months->n_months < MODEL_MONTH_ROWS ? months->n_months : MODEL_MONTH_ROWS;
    for (uint32_t row = 0; row < rows; row++) {
        if (months->months[row].month_day == month_day) return &months->months[row];
    }
    return NULL;
}

static bool month_holds(int32_t month_day, int64_t seconds) {
    int32_t step_month = eutime_month_first(eutime_local_day(seconds, LOCAL_OFFSET_S));
    if (month_day < MODEL_FIRST_DAY || month_day > MODEL_LAST_DAY) return false;
    return eutime_month_first(month_day) == month_day && step_month != 0 && month_day <= step_month;
}

static uint8_t first_problem(const monthend_months *months, const books_monthend_close *request, int64_t seconds) {
    const monthend_month_row *row;
    if (request->reserved != 0u) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (request->call.ticket.person == 0u || seconds <= 0) return BOOKS_MONTHEND_REJECT_BAD_FIELD;
    if (!month_holds(request->month_day, seconds)) return BOOKS_MONTHEND_REJECT_BAD_MONTH;
    row = row_of(months, request->month_day);
    return row != NULL && row->state == MONTHEND_STATE_CLOSED ? BOOKS_MONTHEND_REJECT_ALREADY : 0u;
}

static uint8_t late_problem(const monthend_months *months, int32_t month_day, int64_t seconds) {
    int32_t from_day = eutime_month_next(month_day) + (MODEL_CLOSE_FROM - 1);
    uint32_t stored = months->n_months < MODEL_MONTH_ROWS ? months->n_months : MODEL_MONTH_ROWS;
    if (eutime_local_day(seconds, LOCAL_OFFSET_S) < from_day) return BOOKS_MONTHEND_REJECT_TOO_EARLY;
    if (row_of(months, month_day) == NULL && stored >= MODEL_MONTH_ROWS) return BOOKS_MONTHEND_REJECT_FULL;
    return 0u;
}

model_close model_close_rule(const monthend_months *months, const books_monthend_close *request, int64_t time_us) {
    int64_t seconds = monthcheck_model_seconds(time_us);
    model_close rule = {.first = first_problem(months, request, seconds), .late = 0u};
    if (rule.first == 0u) rule.late = late_problem(months, request->month_day, seconds);
    return rule;
}
