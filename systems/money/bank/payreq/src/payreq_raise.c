#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

enum { PAYREQ_DIGITS_MAX = 10, PAYREQ_DECIMAL = 10 };

typedef struct payreq_title {
    char text[PAYREQ_TITLE_MAX];
    uint32_t len;
} payreq_title;

static void title_add(payreq_title *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += (uint32_t)taken;
}

static void title_number(payreq_title *title, uint32_t number) {
    char digits[PAYREQ_DIGITS_MAX];
    size_t count = 0;
    do {
        digits[PAYREQ_DIGITS_MAX - 1u - count] = (char)('0' + number % PAYREQ_DECIMAL);
        number /= PAYREQ_DECIMAL;
        count++;
    } while (number != 0 && count < PAYREQ_DIGITS_MAX);
    title_add(title, digits + PAYREQ_DIGITS_MAX - count, count);
}

static bool raise_with(ev_out *out, const notify_raise *raise, const payreq_title *title) {
    unsigned char *tail = payreq_emit_notify_raise(out, raise, title->len);
    if (tail == NULL) return true;
    memcpy(tail, title->text, title->len);
    ev_commit(out);
    return true;
}

bool payreq_raise_payment(ev_out *out, uint32_t request, int64_t amount_cents) {
    static const char lead[] = "Payment ";
    static const char rest[] = " overdue";
    payreq_title title = {{0}, 0};
    notify_raise raise = {.kind = BANK_NOTIFY_PAYMENT_OVERDUE, .night = 0, .amount_cents = amount_cents};
    title_add(&title, lead, sizeof lead - 1u);
    title_number(&title, request);
    title_add(&title, rest, sizeof rest - 1u);
    raise.title_bytes = (uint16_t)title.len;
    payreq_subject_put(raise.subject, request);
    return raise_with(out, &raise, &title);
}

bool payreq_raise_gap(ev_out *out, int32_t night, int64_t gap_cents) {
    static const char lead[] = "Card gap ";
    char day[EUTIME_DAY_TEXT_BYTES];
    payreq_title title = {{0}, 0};
    notify_raise raise = {.kind = BANK_NOTIFY_CARD_GAP, .night = night, .amount_cents = gap_cents};
    size_t day_len = eutime_day_to_text(night, day, sizeof day);
    if (day_len == 0 || night < 0) return false;
    title_add(&title, lead, sizeof lead - 1u);
    title_add(&title, day, day_len);
    raise.title_bytes = (uint16_t)title.len;
    payreq_subject_put(raise.subject, (uint32_t)night);
    return raise_with(out, &raise, &title);
}
