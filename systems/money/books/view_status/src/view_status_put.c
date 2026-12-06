#include <stdint.h>
#include <string.h>

#include "systems/money/books/view_status/src/view_status_glue.h"

const books_labels_keys view_status_label_keys = {.label = VIEW_STATUS_KEY_LABEL, .number = VIEW_STATUS_KEY_NUMBER,
                                                  .name = VIEW_STATUS_KEY_NAME, .date = VIEW_STATUS_KEY_DATE,
                                                  .note = VIEW_STATUS_KEY_NOTE};

void view_status_put_person(rows *builder, const money_venue_venue *venue, uint32_t person) {
    books_labels_put_person(builder, view_status_label_keys, venue, person);
}

void view_status_put_account(rows *builder, const bankbook_book *book, uint8_t account) {
    core_str_t label;
    bankbook_account_label(book, account, &label);
    books_labels_put_account(builder, view_status_label_keys, label, account);
}

void view_status_put_device(rows *builder, const fiscal_book *book, uint8_t device) {
    books_labels_put_device(builder, view_status_label_keys, fiscal_device_label(book, device), device);
}

void view_status_put_item_name(rows *builder, uint8_t item) {
    rows_text(builder, VIEW_STATUS_KEY_LABEL, monthend_item_name(item));
}

void view_status_put_kind(rows *builder, uint8_t kind) {
    rows_literal(builder, books_labels_kind_word(kind));
}

uint16_t view_status_currency_of(const bankbook_book *book, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(book, account);
    return held == NULL ? (uint16_t)VIEW_STATUS_CURRENCY_EUR : held->currency;
}

core_str_t view_status_note_of(const char *bytes, size_t cap) {
    const char *stop = memchr(bytes, 0, cap);
    return (core_str_t){bytes, stop == NULL ? cap : (size_t)(stop - bytes)};
}
