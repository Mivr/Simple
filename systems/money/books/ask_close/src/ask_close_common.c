#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/books/ask_close/src/ask_close_glue.h"

static const char ask_close_device_text[] = "device: give a device label or id from devices.";

uint8_t ask_close_held_length(uint8_t length, uint8_t most) {
    return length < most ? length : most;
}

static int32_t ask_close_month_before(int32_t month_day) {
    int32_t before = eutime_month_first(month_day - 1);
    return before >= BOOKS_DAY_MIN ? before : BOOKS_DAY_MIN;
}

void ask_close_month_of(const ask_close_run *run, bool required, ask_close_month *month) {
    args_field field = {.name = "month", .missing = required ? "month: required." : NULL,
                        .wrong = "month: give a month as YYYY-MM.", .bad = "month: give a month that has started."};
    int32_t this_month = eutime_month_first(run->reader->today);
    *month = (ask_close_month){.month_day = ask_close_month_before(this_month)};
    if (argday_month_started(run->reader, &field, &month->month_day) == ARGS_GIVEN) month->given = 1;
}

uint8_t ask_close_chosen(const ask_close_run *run, const args_field *field, const args_keys *words, uint8_t absent) {
    argpick_choice choice = {.words = words};
    if (argpick_exact_word(run->reader, field, &choice) != ARGS_GIVEN) return absent;
    return (uint8_t)(choice.choice + 1u);
}

static bool ask_close_label_is(const books_fiscal_device_set *held, core_str_t name) {
    uint8_t length = ask_close_held_length(held->label_len, BOOKS_DEVICE_LABEL_MAX);
    return name.len == length && (length == 0u || memcmp(held->label, name.ptr, length) == 0);
}

static uint8_t ask_close_device_named(const fiscal_book *book, core_str_t name) {
    const books_fiscal_device_set *held = NULL;
    for (uint8_t device = 1; (held = fiscal_device(book, device)) != NULL; device++) {
        if (ask_close_label_is(held, name)) return device;
    }
    return 0;
}

args_rc ask_close_device(const ask_close_run *run, const char *missing, uint8_t *device) {
    args_field field = {.name = "device", .missing = missing, .wrong = ask_close_device_text, .low = 1,
                        .high = BOOKS_DEVICES_MAX};
    args_ref given = {0};
    args_rc got = argpick_device(run->reader, &field, &given);
    if (got != ARGS_GIVEN) return got;
    *device = given.by_name != 0u ? ask_close_device_named(run->reads->fiscal, given.name) : (uint8_t)given.number;
    if (*device != 0u && fiscal_device(run->reads->fiscal, *device) != NULL) return ARGS_GIVEN;
    *device = 0;
    args_fail(run->reader, ask_close_device_text);
    return ARGS_FAILED;
}
