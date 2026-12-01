#include "systems/club/books/monthend/tests/mefx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { EIK_BODY = 8, EIK_MODULUS = 11, EIK_RETRY = 10, DECIMAL = 10, SEED_BASE = 50000000 };

const char mefx_eik_short[] = "301122330";
const char mefx_eik_long[] = "3011223300049";
const char mefx_eik_other[] = "120998874";

static const uint8_t eik_first[EIK_BODY] = {1, 2, 3, 4, 5, 6, 7, 8};
static const uint8_t eik_second[EIK_BODY] = {3, 4, 5, 6, 7, 8, 9, 10};

ev_t mefx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    size_t row;
    memset(&event, 0, sizeof event);
    for (row = 0; row < monthend_n_types; row++) {
        if (monthend_types[row].id != type) continue;
        if (!ev_put(&event, &monthend_types[row], payload, bytes)) memset(&event, 0xEE, sizeof event);
        return event;
    }
    memset(&event, 0xEE, sizeof event);
    return event;
}

bool mefx_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, length) == 0));
}

int32_t mefx_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int32_t mefx_day_of(int32_t month_first, int32_t day_of_month) {
    return month_first + day_of_month - 1;
}

int64_t mefx_local_utc(int32_t day, int32_t second_of_day) {
    return eutime_local_to_utc(day, second_of_day, CLUB_UTC_OFFSET_S);
}

int64_t mefx_decided_after(int32_t month_first) {
    return mefx_local_utc(mefx_day_of(eutime_month_next(month_first), MEFX_DECIDED_ON), MEFX_NOON_S);
}

static void copy_note(char *note, size_t capacity, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    memset(note, 0, capacity);
    if (length > capacity) length = capacity;
    if (length > 0) memcpy(note, text, length);
}

monthend_mark_t mefx_mark(int32_t month_first, uint8_t item, uint8_t action, const char *note) {
    monthend_mark_t mark;
    memset(&mark, 0, sizeof mark);
    mark.month_day = month_first;
    mark.item = item;
    mark.action = action;
    mark.person = MEFX_PERSON;
    mark.decided_utc = mefx_decided_after(month_first);
    copy_note(mark.note, sizeof mark.note, note);
    return mark;
}

monthend_mark_t mefx_waiver(int32_t month_first, uint8_t item, uint8_t subject, uint8_t report, const char *note) {
    monthend_mark_t mark = mefx_mark(month_first, item, MONTHEND_WAIVE, note);
    mark.subject = subject;
    mark.report = report;
    return mark;
}

monthend_close_t mefx_close(int32_t month_first) {
    monthend_close_t closing;
    memset(&closing, 0, sizeof closing);
    closing.month_day = month_first;
    closing.person = MEFX_PERSON;
    closing.decided_utc = mefx_decided_after(month_first);
    closing.figures.bank_net_cents = 1234500;
    closing.figures.cash_net_cents = -45600;
    closing.figures.invoices_euro_cents = 987000;
    closing.figures.receipts_cents = 2210000;
    closing.figures.fiscal_cents = 2209950;
    closing.figures.undocumented_cents = 31000;
    closing.figures.shift_pay_cents = 512000;
    return closing;
}

monthend_reopen_t mefx_reopen(int32_t month_first, const char *note) {
    monthend_reopen_t reopen;
    memset(&reopen, 0, sizeof reopen);
    reopen.month_day = month_first;
    reopen.person = MEFX_OTHER_PERSON;
    reopen.decided_utc = mefx_decided_after(month_first) + MEFX_DAY_S;
    copy_note(reopen.note, sizeof reopen.note, note);
    return reopen;
}

monthend_class_t mefx_class(const char *eik, uint8_t class_kind) {
    monthend_class_t entry;
    memset(&entry, 0, sizeof entry);
    copy_note(entry.eik, sizeof entry.eik, eik);
    entry.class = class_kind;
    entry.person = MEFX_PERSON;
    return entry;
}

static unsigned weighted(const char *digits, const uint8_t *weights) {
    unsigned sum = 0;
    size_t position;
    for (position = 0; position < EIK_BODY; position++) sum += (unsigned)(digits[position] - '0') * weights[position];
    return sum % EIK_MODULUS;
}

void mefx_eik_of(uint32_t seed, char eik[MONTHEND_EIK_BYTES]) {
    uint32_t body = SEED_BASE + seed;
    unsigned check;
    int position;
    memset(eik, 0, MONTHEND_EIK_BYTES);
    for (position = EIK_BODY - 1; position >= 0; position--) {
        eik[position] = (char)('0' + body % DECIMAL);
        body /= DECIMAL;
    }
    check = weighted(eik, eik_first);
    if (check == EIK_RETRY) check = weighted(eik, eik_second) % EIK_RETRY;
    eik[EIK_BODY] = (char)('0' + check);
}
