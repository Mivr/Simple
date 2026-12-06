#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

void view_status_put_person(rows *builder, const money_venue_venue *venue, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        rows_literal(builder, "nobody");
        return;
    }
    name = money_venue_person_name(venue, person);
    if (name.len > 0u) {
        rows_text(builder, VIEW_STATUS_KEY_NAME, name);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, person);
}

void view_status_put_account(rows *builder, const bankbook_book *book, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    if (held == NULL || held->label_len == 0u) {
        rows_literal(builder, "account ");
        rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, account);
        return;
    }
    rows_text(builder, VIEW_STATUS_KEY_LABEL,
              (core_str_t){held->label, held->label_len < BOOKS_LABEL_MAX ? held->label_len : BOOKS_LABEL_MAX});
}

void view_status_put_device(rows *builder, const fiscal_book *book, uint8_t device) {
    const books_fiscal_device_set *held = fiscal_device(book, device);
    if (held == NULL || held->label_len == 0u) {
        rows_literal(builder, "device ");
        rows_unsigned(builder, VIEW_STATUS_KEY_NUMBER, device);
        return;
    }
    rows_text(builder, VIEW_STATUS_KEY_LABEL,
              (core_str_t){held->label, held->label_len < BOOKS_DEVICE_LABEL_MAX ? held->label_len : BOOKS_DEVICE_LABEL_MAX});
}

void view_status_put_item_name(rows *builder, uint8_t item) {
    rows_text(builder, VIEW_STATUS_KEY_LABEL, monthend_item_name(item));
}

void view_status_put_kind(rows *builder, uint8_t kind) {
    rows_literal(builder, kind == BOOKS_REPORT_VAT ? "vat" : "payments");
}

uint16_t view_status_currency_of(const bankbook_book *book, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    return held == NULL ? (uint16_t)VIEW_STATUS_CURRENCY_EUR : held->currency;
}

core_str_t view_status_note_of(const char *bytes, size_t cap) {
    const char *stop = memchr(bytes, 0, cap);
    return (core_str_t){bytes, stop == NULL ? cap : (size_t)(stop - bytes)};
}
