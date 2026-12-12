#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { NUMBER_DIGITS = 3, DECIMAL = 10, MONTH_TEXT_BYTES = 7 };

static void title_add(monthcheck_title *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += (uint32_t)taken;
}

static void title_word(monthcheck_title *title, const char *word) {
    title_add(title, word, strlen(word));
}

static void title_number(monthcheck_title *title, uint32_t number) {
    char digits[NUMBER_DIGITS];
    size_t count = 0;
    do {
        digits[NUMBER_DIGITS - 1u - count] = (char)('0' + number % DECIMAL);
        number /= DECIMAL;
        count++;
    } while (number != 0 && count < NUMBER_DIGITS);
    title_add(title, digits + NUMBER_DIGITS - count, count);
}

static void title_month(monthcheck_title *title, int32_t month) {
    char text[MONTH_TEXT_BYTES];
    size_t len = eutime_month_to_text(month, text, sizeof text);
    title_add(title, text, len);
}

static void finish(monthcheck_plan *plan) {
    plan->raise.title_bytes = (uint16_t)plan->title.len;
}

void monthcheck_raise(ev_out *out, const monthcheck_plan *plan) {
    unsigned char *tail = monthcheck_emit_notify_raise(out, &plan->raise, plan->title.len);
    if (tail == NULL) return;
    memcpy(tail, plan->title.text, plan->title.len);
    ev_commit(out);
}

void monthcheck_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, int32_t month) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    subject[0] = number;
    monthcheck_subject_month(subject, 1, month);
}

void monthcheck_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], int32_t month) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    monthcheck_subject_month(subject, 0, month);
}

bool monthcheck_plan_numbered(monthcheck_plan *plan, uint16_t kind, uint8_t number, int32_t month) {
    memset(plan, 0, sizeof *plan);
    plan->raise.kind = kind;
    monthcheck_numbered_subject(plan->raise.subject, number, month);
    title_word(&plan->title, kind == BOOKS_NOTIFY_STATEMENT_MISSING ? "Statement " : "Fiscal ");
    title_number(&plan->title, number);
    title_word(&plan->title, " ");
    title_month(&plan->title, month);
    finish(plan);
    return true;
}

bool monthcheck_plan_month(monthcheck_plan *plan, const monthcheck_month_raise *month_raise) {
    memset(plan, 0, sizeof *plan);
    plan->raise.kind = month_raise->kind;
    plan->raise.amount_cents = month_raise->amount_cents;
    monthcheck_month_subject(plan->raise.subject, month_raise->month);
    title_word(&plan->title, month_raise->lead);
    title_month(&plan->title, month_raise->month);
    title_word(&plan->title, month_raise->rest);
    finish(plan);
    return true;
}
