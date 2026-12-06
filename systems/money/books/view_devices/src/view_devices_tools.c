#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_devices/src/view_devices_glue.h"

static void view_devices_put_month_line(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    rows_literal(builder, "  ");
    words_put_month(builder, VIEW_DEVICES_KEY_DATE, month);
    rows_literal(builder, ": ");
    if (!fiscal_active(reads->fiscal, device, month)) {
        rows_literal(builder, "not in use\n");
        return;
    }
    view_devices_put_both_held(builder, reads, device, month);
    rows_literal(builder, "\n");
}

static int32_t view_devices_months_back(int32_t month, int32_t count) {
    while (count-- > 0) month = eutime_month_first(month - 1);
    return month;
}

static void view_devices_put_device(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t first) {
    int32_t month = first;
    view_devices_put_device_line(builder, reads->fiscal, device);
    rows_literal(builder, "\n");
    for (int32_t shown = 0; shown < VIEW_DEVICES_MONTHS_SHOWN; shown++) {
        view_devices_put_month_line(builder, reads, device, month);
        month = eutime_month_next(month);
    }
}

static void view_devices_put_single(rows *builder, const view_devices_inputs *reads, uint8_t device, int32_t month) {
    view_devices_put_device_line(builder, reads->fiscal, device);
    rows_literal(builder, "\n");
    view_devices_put_month_line(builder, reads, device, month);
}

void view_devices_fill_list(rows *builder, const void *subject) {
    const view_devices_subject *held = subject;
    const books_answered *answered = held->answered;
    const fiscal_book *book = held->reads.fiscal;
    bool given = answered->month_given != 0u;
    int32_t month = eutime_month_first(answered->month_day);
    int32_t first = view_devices_months_back(month, VIEW_DEVICES_MONTHS_SHOWN - 1);
    uint8_t count = 0;
    while (fiscal_device(book, (uint8_t)(count + 1u)) != NULL) count++;
    rows_begin(builder, VIEW_DEVICES_SHAPE_HEAD);
    rows_literal(builder, "Devices: ");
    rows_unsigned(builder, VIEW_DEVICES_KEY_NUMBER, count);
    rows_literal(builder, ".\n");
    for (uint8_t device = 1; device <= count; device++) {
        if (given) view_devices_put_single(builder, &held->reads, device, month);
        if (!given) view_devices_put_device(builder, &held->reads, device, first);
    }
}
