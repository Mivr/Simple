#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/club/money/sales/sales.h"
#include "tools/convert/money/tests/money_old_sales.h"

enum { HEADER_BYTES = 32, RECORD_BYTES = 104, PAYLOAD_AT = 24, VERSION_AT = 2 };

static sales_slice_t old_slice;

static const ev_type_t *sales_row(uint16_t type, uint8_t version) {
    for (size_t index = 0; index < sales_n_types; index++) {
        if (sales_types[index].id == type && sales_types[index].ver == version) return &sales_types[index];
    }
    return NULL;
}

static bool fold_record(const unsigned char *record) {
    uint16_t type = (uint16_t)(record[0] | (record[1] << 8));
    const ev_type_t *row = sales_row(type, record[VERSION_AT]);
    ev_t event;
    if (row == NULL) return true;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row, record + PAYLOAD_AT, row->payload)) return false;
    sales_fold(&old_slice, &event);
    return true;
}

bool old_sales_fold_log(const unsigned char *log, uint64_t size) {
    bool folded = true;
    memset(&old_slice, 0, sizeof old_slice);
    for (uint64_t offset = HEADER_BYTES; offset + RECORD_BYTES <= size; offset += RECORD_BYTES) {
        folded = fold_record(log + offset) && folded;
    }
    return folded;
}

static void lane_view(int32_t night, uint8_t reg, night_view *view, uint32_t first) {
    static sales_hour_t hours[SALES_NIGHT_HOURS];
    memset(hours, 0, sizeof hours);
    (void)sales_night_hours(&old_slice, night, reg, hours);
    for (uint32_t hour = 0; hour < LANE_HOURS; hour++) {
        view->receipts[first + hour] = hours[hour].receipts;
        view->cents[first + hour] = hours[hour].cents;
    }
}

void old_sales_view(int32_t night, night_view *view) {
    const sales_night_t *old = sales_night(&old_slice, night);
    memset(view, 0, sizeof *view);
    view->night = night;
    view->source = old == NULL ? SALES_SOURCE_NONE : old->source;
    view->final = sales_night_final(&old_slice, night) ? 1u : 0u;
    lane_view(night, SALES_REG_DOOR, view, 0);
    lane_view(night, SALES_REG_BAR, view, LANE_HOURS);
}
