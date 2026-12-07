#include "systems/money/books/monthend/tests/monthend_fuzz.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/tests/monthend_world.h"

enum {
    NOTES = 10, SECONDS_PICKS = 8, PERSONS = 4, EIKS = 8, EXTREMES = 16, MESSY = 32, CALL_MESSES = 6,
    FIRST_DAY = 10957, PAST_LAST = 47482, MICROS = 1000000, OFTEN = 160
};

static int32_t pool[FUZZ_POOL_MONTHS];
static const uint32_t persons[PERSONS] = {0u, WORLD_PERSON, WORLD_OTHER_PERSON, UINT32_MAX};
static const int32_t second_picks[SECONDS_PICKS] = {0, 1, 7199, 7200, 43200, 79199, 86399, 3600};
static const int64_t extreme_seconds[EXTREMES] = {INT64_MIN, 0, -1, 1, -86400, 9000000000000, 4102444800,
                                                  4102444799, 946684800, 946684799, 7258118400, 1, 0, 2, 3, 4};

static const struct {
    const char *text;
    size_t length;
} notes[NOTES] = {{"", 0},        {"Counted twice", 13}, {"Late invoice", 12}, {"\x01" "bad", 4},
                  {"\xff\xfe", 2}, {"Ok\0junk", 7},       {"\xd0\x9a\xd0\xb0", 4}, {"\x7f", 1},
                  {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 48},
                  {"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", 56}};

void monthend_fuzz_require(bool holds) {
    if (!holds) abort();
}

void fuzz_pools(void) {
    static const char *const texts[] = {"2026-08", "2026-09", "2026-10", "2026-11", "2026-12", "2000-01",
                                        "2099-12", "2007-01", "2019-12"};
    for (uint32_t index = 0; index < sizeof texts / sizeof texts[0]; index++) pool[index] = world_month(texts[index]);
    pool[9] = PAST_LAST;
    pool[10] = world_month("2026-10") + 1;
    pool[11] = FIRST_DAY - 31;
    pool[12] = INT32_MIN;
    pool[13] = INT32_MAX;
}

int32_t fuzz_pool_month(uint32_t index) {
    return pool[index % FUZZ_POOL_MONTHS];
}

static void put_text(char *place, size_t capacity, uint8_t pick) {
    size_t length = notes[pick % NOTES].length;
    memset(place, 0, capacity);
    memcpy(place, notes[pick % NOTES].text, length < capacity ? length : capacity);
}

static int64_t time_of(const uint8_t *seed, int32_t month_day) {
    int32_t base = month_day >= FIRST_DAY && month_day < PAST_LAST ? eutime_month_first(month_day) : pool[2];
    int64_t utc;
    if (seed[2] >= 256 - EXTREMES) {
        int64_t seconds = extreme_seconds[seed[2] % EXTREMES];
        return seconds == INT64_MIN ? INT64_MIN : seconds * MICROS + (seed[13] & 1u) * (MICROS - 1);
    }
    utc = eutime_local_to_utc(base + (int32_t)(seed[2] % 64u), second_picks[seed[13] % SECONDS_PICKS], MONTHEND_UTC_OFFSET_S);
    return utc * MICROS + (seed[13] >> 7) * (MICROS - 1);
}

static void put_eik(char eik[MONTHEND_EIK_BYTES], uint8_t pick, uint8_t extra) {
    static const char *const fixed[] = {"301122330", "3011223300049", "120998874", "123", "301122331",
                                        "30112233A"};
    uint8_t which = pick % EIKS;
    memset(eik, 0, MONTHEND_EIK_BYTES);
    if (which < sizeof fixed / sizeof fixed[0]) memcpy(eik, fixed[which], strlen(fixed[which]));
    if (which == 6) world_eik_of((uint32_t)extra * 2u, eik);
    if (which == 7) world_eik_of((uint32_t)extra * 3u + 1u, eik);
}

static void read_marked(const uint8_t *seed, books_monthend_marked *mark) {
    memset(mark, 0, sizeof *mark);
    mark->month_day = fuzz_pool_month(seed[1]);
    mark->item = seed[3] % 11u;
    mark->action = seed[4] % 5u;
    mark->subject = seed[5] < OFTEN ? 0u : (seed[5] >= 250 ? seed[5] : seed[5] % 19u);
    mark->report = seed[6] < OFTEN ? 0u : seed[6] % 4u;
    mark->person = persons[seed[8] % PERSONS];
    mark->reserved2 = seed[11] == 0u ? 1u : 0u;
    put_text(mark->note, sizeof mark->note, mark->action == BOOKS_MARK_WITHDRAW && seed[7] < OFTEN ? 0u : seed[7]);
}

static void read_closed(const uint8_t *seed, books_monthend_closed *closing) {
    memset(closing, 0, sizeof *closing);
    closing->month_day = fuzz_pool_month(seed[1]);
    closing->person = persons[seed[8] % PERSONS];
    closing->figures.bank_net_cents = seed[15] % 3u;
    closing->figures.shift_pay_cents = seed[15] >= 250 ? INT64_MIN : 0;
}

static void read_reopened(const uint8_t *seed, books_monthend_reopened *reopen) {
    memset(reopen, 0, sizeof *reopen);
    reopen->month_day = fuzz_pool_month(seed[1]);
    reopen->person = persons[seed[8] % PERSONS];
    put_text(reopen->note, sizeof reopen->note, seed[7]);
}

static void read_class(const uint8_t *seed, books_monthend_class_set *entry) {
    memset(entry, 0, sizeof *entry);
    put_eik(entry->eik, seed[9], seed[14]);
    entry->supplier_class = seed[10] % 12u;
    entry->person = persons[seed[8] % PERSONS];
    entry->reserved = seed[11] == 1u ? 1u : 0u;
    entry->reserved2 = seed[11] == 2u ? 1u : 0u;
}

void monthend_fuzz_read_stored(const uint8_t *seed, fuzz_record *record) {
    static const uint16_t kinds[] = {BOOKS_MONTHEND_MARKED, BOOKS_MONTHEND_CLOSED, BOOKS_MONTHEND_REOPENED,
                                     BOOKS_MONTHEND_CLASS_SET, BOOKS_MONTHEND_REJECTED};
    static const uint32_t lengths[] = {sizeof(books_monthend_marked), sizeof(books_monthend_closed),
                                       sizeof(books_monthend_reopened), sizeof(books_monthend_class_set),
                                       sizeof(books_monthend_rejected)};
    uint32_t which = seed[0] % 5u;
    memset(record, 0, sizeof *record);
    record->kind = kinds[which];
    record->length = lengths[which];
    record->time_us = time_of(seed, fuzz_pool_month(seed[1]));
    if (which == 0) read_marked(seed, &record->body.marked);
    if (which == 1) read_closed(seed, &record->body.closed);
    if (which == 2) read_reopened(seed, &record->body.reopened);
    if (which == 3) read_class(seed, &record->body.class_set);
    if (which == 4) {
        record->body.rejected = monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CONFIRM, fuzz_pool_month(seed[1]),
                                                   (uint8_t)(1u + seed[3] % 9u), seed[4]);
    }
}

static void mess_call(call_request *call, uint8_t pick) {
    if (pick >= MESSY / 2) return;
    if (pick % CALL_MESSES == 0) call->ticket.tool = CALL_TOOL_MAX + 1u;
    if (pick % CALL_MESSES == 1) call->ticket.caller = 0;
    if (pick % CALL_MESSES == 2) call->address.slot = CALL_SLOT_MAX + 1u;
    if (pick % CALL_MESSES == 3) call->address.system = 0;
    if (pick % CALL_MESSES == 4) call->args_bytes = CALL_ARGS_MAX + 1u;
    if (pick % CALL_MESSES == 5) call->ticket.caller = CALL_CALLER_LOGGED + 1u;
}

static uint8_t length_of(const char *text, size_t capacity, uint8_t mess) {
    size_t length = 0;
    while (length < capacity && text[length] != 0) length++;
    if (mess == 3u) return (uint8_t)(length + 1u);
    return mess == 4u && length > 0 ? (uint8_t)(length - 1u) : (uint8_t)length;
}

static void read_confirm(const uint8_t *seed, fuzz_record *record) {
    books_monthend_confirm *event = &record->body.confirm;
    books_monthend_marked mark;
    uint8_t mess = seed[11] < MESSY ? seed[11] % 8u : 0u;
    read_marked(seed, &mark);
    event->call = monthend_bench_call(mark.person);
    event->month_day = mark.month_day;
    event->item = mark.item;
    event->action = mark.action;
    event->subject = mark.subject;
    event->report = mark.report;
    memcpy(event->note, mark.note, sizeof event->note);
    event->note_len = length_of(event->note, sizeof event->note, mess);
    if (mess == 5u) event->reserved[seed[14] % sizeof event->reserved] = 1u;
    if (mess == 6u) event->note_len = (uint8_t)(MONTHEND_NOTE_BYTES + 1u + seed[14] % 200u);
    mess_call(&event->call, seed[12]);
    record->kind = BOOKS_MONTHEND_CONFIRM;
    record->length = sizeof *event;
}

static void read_supplier(const uint8_t *seed, fuzz_record *record) {
    books_monthend_set_supplier_class *event = &record->body.supplier;
    uint8_t mess = seed[11] < MESSY ? seed[11] % 8u : 0u;
    event->call = monthend_bench_call(persons[seed[8] % PERSONS]);
    put_eik(event->eik, seed[9], seed[14]);
    event->supplier_class = seed[10] % 12u;
    event->eik_len = length_of(event->eik, sizeof event->eik, mess);
    if (mess == 5u) event->reserved = 1u;
    if (mess == 6u) event->eik_len = (uint8_t)(MONTHEND_EIK_BYTES + 1u + seed[14] % 200u);
    mess_call(&event->call, seed[12]);
    record->kind = BOOKS_MONTHEND_SET_SUPPLIER_CLASS;
    record->length = sizeof *event;
}

static void read_reopen(const uint8_t *seed, fuzz_record *record) {
    books_monthend_reopen *event = &record->body.reopen;
    uint8_t mess = seed[11] < MESSY ? seed[11] % 8u : 0u;
    event->call = monthend_bench_call(persons[seed[8] % PERSONS]);
    event->month_day = fuzz_pool_month(seed[1]);
    put_text(event->reason, sizeof event->reason, seed[7]);
    event->reason_len = length_of(event->reason, sizeof event->reason, mess);
    if (mess == 5u) event->reserved[seed[14] % sizeof event->reserved] = 1u;
    if (mess == 6u) event->reason_len = (uint8_t)(MONTHEND_REOPEN_NOTE_BYTES + 1u + seed[14] % 190u);
    mess_call(&event->call, seed[12]);
    record->kind = BOOKS_MONTHEND_REOPEN;
    record->length = sizeof *event;
}

void fuzz_read_request(const uint8_t *seed, fuzz_record *record) {
    uint32_t which = seed[0] % 4u;
    memset(record, 0, sizeof *record);
    record->time_us = time_of(seed, fuzz_pool_month(seed[1]));
    if (which == 0) read_confirm(seed, record);
    if (which == 1) read_supplier(seed, record);
    if (which == 2) read_reopen(seed, record);
    if (which != 3) return;
    read_closed(seed, &record->body.closed);
    record->kind = BOOKS_MONTHEND_CLOSED;
    record->length = sizeof record->body.closed;
    record->close_check = true;
}
