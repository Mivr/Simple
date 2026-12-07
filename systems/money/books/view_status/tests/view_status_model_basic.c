#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/euro/euro.h"
#include "systems/money/books/monthend/monthend.h"
#include "systems/money/books/view_status/tests/view_status_model.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { LAST_CALENDAR_DAY = 84005, NUMBER_DIGITS = 24, SHOWN_MONTH = 8 };

void model_bytes(model_buffer *buffer, const void *bytes, size_t length) {
    if (length == 0u) return;
    memcpy(buffer->bytes + buffer->length, bytes, length);
    buffer->length += length;
}

void model_text(model_buffer *buffer, const char *text) {
    model_bytes(buffer, text, strlen(text));
}

void model_unsigned(model_buffer *buffer, uint64_t value) {
    char digits[NUMBER_DIGITS];
    int length = snprintf(digits, sizeof digits, "%llu", (unsigned long long)value);
    model_bytes(buffer, digits, (size_t)length);
}

void view_status_model_cents(model_buffer *buffer, int64_t cents) {
    uint64_t magnitude = cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
    if (cents < 0) model_text(buffer, "-");
    model_unsigned(buffer, magnitude / 100u);
    model_text(buffer, ".");
    model_text(buffer, magnitude % 100u < 10u ? "0" : "");
    model_unsigned(buffer, magnitude % 100u);
}

void model_euro(model_buffer *buffer, int64_t cents) {
    view_status_model_cents(buffer, cents);
    model_text(buffer, " EUR");
}

static int32_t model_clamp(int64_t day) {
    if (day < 0) return 0;
    return day > LAST_CALENDAR_DAY ? LAST_CALENDAR_DAY : (int32_t)day;
}

void view_status_model_date(model_buffer *buffer, int64_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(model_clamp(day), shown, sizeof shown);
    model_bytes(buffer, shown, length);
}

void model_month(model_buffer *buffer, int64_t day) {
    char shown[SHOWN_MONTH];
    size_t length = eutime_month_to_text(eutime_month_first(model_clamp(day)), shown, sizeof shown);
    model_bytes(buffer, shown, length);
}

void model_person(model_buffer *buffer, const model_state *state, uint32_t person) {
    core_str_t name;
    if (person == 0u) {
        model_text(buffer, "nobody");
        return;
    }
    name = money_venue_person_name(state->reads.venue, person);
    if (name.len > 0u) {
        model_bytes(buffer, name.ptr, name.len);
        return;
    }
    model_text(buffer, "person ");
    model_unsigned(buffer, person);
}

void model_item_name(model_buffer *buffer, uint8_t item) {
    core_str_t name = monthend_item_name(item);
    model_bytes(buffer, name.ptr, name.len);
}

static size_t model_label_length(uint8_t length, size_t room) {
    return length < room ? length : room;
}

void model_account(model_buffer *buffer, const model_state *state, uint8_t account) {
    const books_bankbook_account_set *held = bankbook_account(state->reads.bank, account);
    if (held == NULL || held->label_len == 0u) {
        model_text(buffer, "account ");
        model_unsigned(buffer, account);
        return;
    }
    model_bytes(buffer, held->label, model_label_length(held->label_len, BOOKS_LABEL_MAX));
}

void model_device(model_buffer *buffer, const model_state *state, uint8_t device) {
    const books_fiscal_device_set *held = fiscal_device(state->reads.fiscal, device);
    if (held == NULL || held->label_len == 0u) {
        model_text(buffer, "device ");
        model_unsigned(buffer, device);
        return;
    }
    model_bytes(buffer, held->label, model_label_length(held->label_len, BOOKS_DEVICE_LABEL_MAX));
}
