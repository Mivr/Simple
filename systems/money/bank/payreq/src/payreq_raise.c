#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

enum { PAYREQ_DIGITS_MAX = 10, PAYREQ_DECIMAL = 10 };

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

void payreq_raise(ev_out *out, const payreq_plan *plan) {
    unsigned char *tail = payreq_emit_notify_raise(out, &plan->raise, plan->title.len);
    if (tail == NULL) return;
    memcpy(tail, plan->title.text, plan->title.len);
    ev_commit(out);
}

void payreq_plan_payment(payreq_plan *plan, uint32_t request, int64_t amount_cents) {
    static const char lead[] = "Payment ";
    static const char rest[] = " overdue";
    memset(plan, 0, sizeof *plan);
    plan->raise = (notify_raise){.kind = BANK_NOTIFY_PAYMENT_OVERDUE, .night = 0, .amount_cents = amount_cents};
    title_add(&plan->title, lead, sizeof lead - 1u);
    title_number(&plan->title, request);
    title_add(&plan->title, rest, sizeof rest - 1u);
    plan->raise.title_bytes = (uint16_t)plan->title.len;
    payreq_subject_put(plan->raise.subject, request);
}

bool payreq_plan_gap(payreq_plan *plan, int32_t night, int64_t gap_cents) {
    static const char lead[] = "Card gap ";
    char day[EUTIME_DAY_TEXT_BYTES];
    size_t day_len = eutime_day_to_text(night, day, sizeof day);
    memset(plan, 0, sizeof *plan);
    if (day_len == 0 || night < 0) return false;
    plan->raise = (notify_raise){.kind = BANK_NOTIFY_CARD_GAP, .night = night, .amount_cents = gap_cents};
    title_add(&plan->title, lead, sizeof lead - 1u);
    title_add(&plan->title, day, day_len);
    plan->raise.title_bytes = (uint16_t)plan->title.len;
    payreq_subject_put(plan->raise.subject, (uint32_t)night);
    return true;
}
