#include <stdint.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/money/invoices/watch/src/watch_inner.h"

enum { DIGITS_MAX = 10, DECIMAL = 10, CONTROL_LAST = 0x1F, DELETE = 0x7F };

static const char title_lead[] = "Unpaid invoice ";

typedef struct watch_title {
    char text[sizeof title_lead + INVOICES_NUMBER_MAX];
    uint32_t len;
} watch_title;

static void title_add(watch_title *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += (uint32_t)taken;
}

static void title_number(watch_title *title, uint32_t number) {
    char digits[DIGITS_MAX];
    size_t count = 0;
    do {
        digits[DIGITS_MAX - 1u - count] = (char)('0' + number % DECIMAL);
        number /= DECIMAL;
        count++;
    } while (number != 0 && count < DIGITS_MAX);
    title_add(title, digits + DIGITS_MAX - count, count);
}

static uint32_t title_cut(const watch_title *title) {
    const unsigned char *bytes = (const unsigned char *)title->text;
    uint32_t taken = 0;
    while (taken < title->len) {
        uint32_t sequence = (uint32_t)json_utf8_seq_len(bytes + taken, title->len - taken);
        if (sequence == 0) sequence = 1;
        if (taken + sequence > NOTIFY_TITLE_MAX) break;
        taken += sequence;
    }
    return taken;
}

static uint32_t before_zero(const char *text, uint32_t len) {
    const char *zero = memchr(text, 0, len);
    uint32_t kept = zero == NULL ? len : (uint32_t)(zero - text);
    for (uint32_t place = kept; place < len; place++) {
        if (text[place] != 0) return 0;
    }
    return kept;
}

static bool printable(const char *text, uint32_t len) {
    const unsigned char *bytes = (const unsigned char *)text;
    uint32_t place = 0;
    while (place < len) {
        uint32_t sequence;
        if (bytes[place] <= CONTROL_LAST || bytes[place] == DELETE) return false;
        sequence = (uint32_t)json_utf8_seq_len(bytes + place, len - place);
        if (sequence == 0) return false;
        place += sequence;
    }
    return true;
}

static void title_of(const money_invoices_slice *invoices, uint32_t invoice, watch_title *title) {
    core_str_t number = money_invoices_text_of(invoices, invoice, INVOICES_FIELD_NUMBER);
    title->len = 0;
    title_add(title, title_lead, sizeof title_lead - 1u);
    if (number.len != 0) {
        title_add(title, number.ptr, number.len);
        return;
    }
    title_add(title, "#", 1);
    title_number(title, invoice);
}

void watch_raise_unpaid(ev_out *out, const money_invoices_slice *invoices, uint32_t invoice) {
    watch_title title;
    notify_raise raise = {.kind = INVOICES_NOTIFY_UNPAID, .night = 0};
    unsigned char *tail;
    uint32_t len;
    title_of(invoices, invoice, &title);
    len = before_zero(title.text, title_cut(&title));
    if (len == 0 || !printable(title.text, len)) return;
    raise.title_bytes = (uint16_t)len;
    raise.amount_cents = money_invoices_gross_cents(invoices, invoice);
    watch_subject_put(raise.subject, invoice);
    tail = watch_emit_notify_raise(out, &raise, len);
    if (tail == NULL) return;
    memcpy(tail, title.text, len);
    ev_commit(out);
}
