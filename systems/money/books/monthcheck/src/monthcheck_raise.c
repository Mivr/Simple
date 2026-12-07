#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

enum { NUMBER_DIGITS = 3, DECIMAL = 10, MONTH_TEXT_BYTES = 7 };

typedef struct monthcheck_title {
    char text[NOTIFY_TITLE_MAX];
    uint32_t len;
} monthcheck_title;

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

static bool raise_with(ev_out *out, notify_raise *raise, const monthcheck_title *title) {
    unsigned char *tail;
    raise->title_bytes = (uint16_t)title->len;
    tail = monthcheck_emit_notify_raise(out, raise, title->len);
    if (tail == NULL) return true;
    memcpy(tail, title->text, title->len);
    ev_commit(out);
    return true;
}

void monthcheck_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, int32_t month) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    subject[0] = number;
    monthcheck_subject_month(subject, 1, month);
}

void monthcheck_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], int32_t month, uint8_t closes) {
    memset(subject, 0, BOOKS_SUBJECT_BYTES);
    monthcheck_subject_month(subject, 0, month);
    subject[MONTHCHECK_CLOSES_AT] = closes;
}

bool monthcheck_raise_numbered(ev_out *out, uint16_t kind, uint8_t number, int32_t month) {
    notify_raise raise = {.kind = kind, .night = 0, .amount_cents = 0};
    monthcheck_title title = {{0}, 0};
    monthcheck_numbered_subject(raise.subject, number, month);
    title_word(&title, kind == BOOKS_NOTIFY_STATEMENT_MISSING ? "Statement " : "Fiscal ");
    title_number(&title, number);
    title_word(&title, " ");
    title_month(&title, month);
    return raise_with(out, &raise, &title);
}

bool monthcheck_raise_month(ev_out *out, const monthcheck_month_raise *month_raise) {
    notify_raise raise = {.kind = month_raise->kind, .night = 0, .amount_cents = month_raise->amount_cents};
    monthcheck_title title = {{0}, 0};
    monthcheck_month_subject(raise.subject, month_raise->month, month_raise->closes);
    title_word(&title, month_raise->lead);
    title_month(&title, month_raise->month);
    title_word(&title, month_raise->rest);
    return raise_with(out, &raise, &title);
}
