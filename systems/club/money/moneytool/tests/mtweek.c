#include "systems/club/money/moneytool/tests/mtfx.h"

static const mtfx_receipt_t friday_door = {SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1000, 0, 0, 0};
static const mtfx_receipt_t friday_bar_cash = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 9000, 0, 0, 0};
static const mtfx_receipt_t friday_bar_tip = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1114, 0, 80};
static const mtfx_receipt_t friday_bar_card = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1114, 0, 0};
static const mtfx_receipt_t friday_bar_last = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1120, 0, 0};
static const mtfx_receipt_t saturday_door = {SALES_REG_DOOR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 1700, 0, 0, 0};
static const mtfx_receipt_t saturday_bar_cash = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 7000, 0, 0, 0};
static const mtfx_receipt_t saturday_bar_tip = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1048, 0, 40};
static const mtfx_receipt_t saturday_bar_card = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1061, 0, 0};
static const mtfx_receipt_t saturday_bar_last = {SALES_REG_BAR, SALES_STATUS_COMPLETE, SALES_KIND_SALE, 0, 1062, 0, 0};
static const mtfx_receipt_t voided = {SALES_REG_BAR, SALES_STATUS_VOID, SALES_KIND_SALE, 0, 650, 0, 0};
static const mtfx_receipt_t open_large = {SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE, 0, 1000, 0, 0};
static const mtfx_receipt_t open_small = {SALES_REG_BAR, SALES_STATUS_OPEN, SALES_KIND_SALE, 0, 850, 0, 0};

static const int64_t saturday_parts[4] = {110000, 170000, 105000, 35000};

static bool fill_friday(void) {
    const char *date = "2026-12-04";
    return mtfx_receipts(1000, 31, date, &friday_door) && mtfx_receipts(1100, 1, date, &friday_bar_cash) &&
           mtfx_receipts(1200, 47, date, &friday_bar_tip) && mtfx_receipts(1300, 38, date, &friday_bar_card) &&
           mtfx_receipts(1400, 1, date, &friday_bar_last) && mtfx_receipts(1500, 2, date, &voided) &&
           mtfx_event("8a0c2f6e-51d3-4b7a-8e19-6c4d2b9f0a37", date, 22, 6, "Friday Session", 1) &&
           mtfx_forecast(date, FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-01", 11, 30), 120000, 0, NULL);
}

static bool fill_saturday(void) {
    const char *date = "2026-12-05";
    return mtfx_receipts(2000, 20, date, &saturday_door) && mtfx_receipts(2100, 1, date, &saturday_bar_cash) &&
           mtfx_receipts(2200, 107, date, &saturday_bar_tip) && mtfx_receipts(2400, 2, date, &saturday_bar_card) &&
           mtfx_receipts(2500, 1, date, &saturday_bar_last) && mtfx_receipts(2600, 3, date, &voided) &&
           mtfx_receipts(2700, 1, date, &open_large) && mtfx_receipts(2701, 1, date, &open_small) &&
           mtfx_event("3f1e9a52-7c4b-4d2e-9a61-0b5c8d7e2f10", date, 23, 7, "Deep Frequencies", 1) &&
           mtfx_forecast(date, FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-01", 11, 30), 140000, 15, saturday_parts);
}

static bool fill_thursday(void) {
    const char *date = "2026-12-10";
    return mtfx_event("c7d94e21-0b6a-4f58-a3e2-91f05d8b6c4a", date, 21, 5, "Vinyl Thursday", 1) &&
           mtfx_forecast(date, FORECAST_SOURCE_IMPORT, mtfx_local("2026-12-01", 11, 30), 60000, 0, NULL);
}

bool mtfx_example_week(void) {
    return fill_friday() && fill_saturday() && fill_thursday();
}
