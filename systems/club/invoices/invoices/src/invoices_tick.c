#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/invoices/invoices/src/invoices_internal.h"

enum { TITLE_DIGITS = 10, DECIMAL = 10 };

static const char title_lead[] = "Unpaid invoice ";

typedef struct {
    char text[sizeof title_lead + INVOICES_NUMBER_MAX];
    size_t len;
} title_t;

static void title_add(title_t *title, const char *text, size_t len) {
    size_t room = sizeof title->text - title->len;
    size_t taken = len < room ? len : room;
    memcpy(title->text + title->len, text, taken);
    title->len += taken;
}

static void title_add_number(title_t *title, uint32_t number) {
    char digits[TITLE_DIGITS];
    size_t count = 0;
    do {
        digits[TITLE_DIGITS - 1u - count] = (char)('0' + number % DECIMAL);
        number /= DECIMAL;
        count++;
    } while (number != 0 && count < TITLE_DIGITS);
    title_add(title, digits + TITLE_DIGITS - count, count);
}

static core_str_t title_of(const invoices_view_t *view, uint32_t invoice, title_t *title) {
    core_str_t number = invoices_text(view->texts, invoice, INVOICES_FIELD_NUMBER);
    core_str_t made;
    title->len = 0;
    title_add(title, title_lead, sizeof title_lead - 1u);
    if (number.len != 0) {
        title_add(title, number.ptr, number.len);
    } else {
        title_add(title, "#", 1);
        title_add_number(title, invoice);
    }
    made.ptr = title->text;
    made.len = title->len;
    return made;
}

static void raise_unpaid(const invoices_view_t *view, const ev_t *tick, uint32_t now_utc, uint32_t invoice,
                         rx_emit_t *out) {
    uint8_t subject[CLUB_ID_BYTES];
    title_t title;
    ev_t event;
    core_str_t text = title_of(view, invoice, &title);
    club_id_from_u32(subject, invoice);
    if (!notify_raise_make(&event, NOTIFY_KIND_INVOICE_UNPAID, 0, now_utc, subject,
                           invoices_gross_cents(view->slice, invoice), text)) {
        return;
    }
    invoices_append(out, tick, &event);
}

static bool due_to_raise(const invoices_view_t *view, uint32_t invoice, int32_t today) {
    uint8_t subject[CLUB_ID_BYTES];
    if (!invoices_notify_dates_hold(view->slice, invoice, today)) return false;
    club_id_from_u32(subject, invoice);
    if (notify_raised(view->notify, NOTIFY_KIND_INVOICE_UNPAID, subject)) return false;
    return invoices_pay_state(view->slice, view->ledger, &view->requests, invoice) == INVOICES_PAY_UNPAID;
}

static const ev_type_t *tick_row(void) {
    size_t row;
    for (row = 0; row < club_root_n_types; row++) {
        if (club_root_types[row].id == CLUB_TICK) return &club_root_types[row];
    }
    return NULL;
}

static bool tick_now(const ev_t *event, uint32_t *now_utc) {
    club_tick_t tick;
    if (!ev_get(event, tick_row(), &tick, sizeof tick)) return false;
    if (tick.now_utc <= 0 || tick.now_utc > (int64_t)UINT32_MAX) return false;
    *now_utc = (uint32_t)tick.now_utc;
    return true;
}

void invoices_tick(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    invoices_view_t view;
    uint32_t now_utc = 0;
    uint32_t invoice;
    int32_t today;
    if (slices == NULL || event == NULL || out == NULL || !invoices_view_bind(&view, slices)) return;
    if (!tick_now(event, &now_utc)) return;
    today = eutime_local_day(now_utc, CLUB_UTC_OFFSET_S);
    for (invoice = 1; invoice <= invoices_used(view.slice); invoice++) {
        if (!due_to_raise(&view, invoice, today)) continue;
        raise_unpaid(&view, event, now_utc, invoice, out);
        return;
    }
}
