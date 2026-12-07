#include "systems/money/books/monthend/tests/monthend_world.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { EIK_BODY = 8, EIK_MODULUS = 11, EIK_RETRY = 10, DECIMAL = 10, SEED_BASE = 50000000 };

const char world_eik_short[] = "301122330";
const char world_eik_long[] = "3011223300049";
const char world_eik_other[] = "120998874";

static const uint8_t eik_first[EIK_BODY] = {1, 2, 3, 4, 5, 6, 7, 8};
static const uint8_t eik_second[EIK_BODY] = {3, 4, 5, 6, 7, 8, 9, 10};

int32_t world_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int32_t world_day_of(int32_t month_first, int32_t day_of_month) {
    return month_first + day_of_month - 1;
}

int64_t world_local_utc(int32_t day, int32_t second_of_day) {
    return eutime_local_to_utc(day, second_of_day, MONTHEND_UTC_OFFSET_S);
}

int64_t world_decided_after(int32_t month_first) {
    return world_local_utc(world_day_of(eutime_month_next(month_first), WORLD_DECIDED_ON), WORLD_NOON_S);
}

bool world_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, length) == 0));
}

static uint8_t copy_text(char *place, size_t capacity, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    memset(place, 0, capacity);
    if (length > capacity) length = capacity;
    if (length > 0) memcpy(place, text, length);
    return (uint8_t)length;
}

world_mark world_confirm(int32_t month_first, uint8_t item, uint8_t action, const char *note) {
    world_mark mark;
    memset(&mark, 0, sizeof mark);
    mark.request.call = monthend_bench_call(WORLD_PERSON);
    mark.request.month_day = month_first;
    mark.request.item = item;
    mark.request.action = action;
    mark.request.note_len = copy_text(mark.request.note, sizeof mark.request.note, note);
    mark.seconds = world_decided_after(month_first);
    return mark;
}

world_mark world_waiver(int32_t month_first, uint8_t item, uint8_t subject, const char *note) {
    world_mark mark = world_confirm(month_first, item, BOOKS_MARK_WAIVE, note);
    mark.request.subject = subject;
    return mark;
}

void world_set_note(world_mark *mark, const char *note) {
    mark->request.note_len = copy_text(mark->request.note, sizeof mark->request.note, note);
}

world_close world_closing(int32_t month_first) {
    world_close closing;
    memset(&closing, 0, sizeof closing);
    closing.fact.month_day = month_first;
    closing.fact.person = WORLD_PERSON;
    closing.seconds = world_decided_after(month_first);
    closing.fact.figures.bank_net_cents = 1234500;
    closing.fact.figures.cash_net_cents = -45600;
    closing.fact.figures.invoices_euro_cents = 987000;
    closing.fact.figures.receipts_cents = 2210000;
    closing.fact.figures.fiscal_cents = 2209950;
    closing.fact.figures.undocumented_cents = 31000;
    closing.fact.figures.shift_pay_cents = 512000;
    return closing;
}

world_reopen world_reopening(int32_t month_first, const char *note) {
    world_reopen reopen;
    memset(&reopen, 0, sizeof reopen);
    reopen.request.call = monthend_bench_call(WORLD_OTHER_PERSON);
    reopen.request.month_day = month_first;
    reopen.request.reason_len = copy_text(reopen.request.reason, sizeof reopen.request.reason, note);
    reopen.seconds = world_decided_after(month_first) + WORLD_DAY_S;
    return reopen;
}

world_class world_class_of(const char *eik, uint8_t class_kind) {
    world_class entry;
    memset(&entry, 0, sizeof entry);
    entry.request.call = monthend_bench_call(WORLD_PERSON);
    entry.request.eik_len = copy_text(entry.request.eik, sizeof entry.request.eik, eik);
    entry.request.supplier_class = class_kind;
    entry.seconds = world_decided_after(world_month("2026-10"));
    return entry;
}

static unsigned weighted(const char *digits, const uint8_t *weights) {
    unsigned sum = 0;
    for (size_t position = 0; position < EIK_BODY; position++) sum += (unsigned)(digits[position] - '0') * weights[position];
    return sum % EIK_MODULUS;
}

void world_eik_of(uint32_t seed, char eik[MONTHEND_EIK_BYTES]) {
    uint32_t body = SEED_BASE + seed;
    unsigned check;
    memset(eik, 0, MONTHEND_EIK_BYTES);
    for (int position = EIK_BODY - 1; position >= 0; position--) {
        eik[position] = (char)('0' + body % DECIMAL);
        body /= DECIMAL;
    }
    check = weighted(eik, eik_first);
    if (check == EIK_RETRY) check = weighted(eik, eik_second) % EIK_RETRY;
    eik[EIK_BODY] = (char)('0' + check);
}

books_monthend_marked world_key(int32_t month_first, uint8_t item, uint8_t subject, uint8_t report) {
    books_monthend_marked key;
    memset(&key, 0, sizeof key);
    key.month_day = month_first;
    key.item = item;
    key.subject = subject;
    key.report = report;
    return key;
}

books_monthend_marked world_marked(const world_mark *mark) {
    books_monthend_marked fact = world_key(mark->request.month_day, mark->request.item, mark->request.subject,
                                           mark->request.report);
    fact.action = mark->request.action;
    fact.person = mark->request.call.ticket.person;
    memcpy(fact.note, mark->request.note, sizeof fact.note);
    return fact;
}

const monthend_mark_row *world_held(int32_t month_first, uint8_t item, uint8_t subject, uint8_t report) {
    books_monthend_marked key = world_key(month_first, item, subject, report);
    return monthend_mark_of(bench_months(), &key);
}
