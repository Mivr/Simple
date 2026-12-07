#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "tools/convert/money/tests/money_generated.h"
#include "tools/convert/money/tests/money_kit.h"

static int32_t nights[NIGHTS_MAX];

static convert_rc convert_generated(uint64_t seed, bool every_kind) {
    convert_report report;
    if (!convert_money_kit_reset()) return CONVERT_ARG;
    generated_log(seed, every_kind);
    return convert_money_kit_convert(&report);
}

static bool is_figures_of(const kit_record *record, int32_t night) {
    if (record->type != RAWFILE_EVENT || record->system != KIT_MONEY + 1u || record->head.kind != MONEY_SALES_NIGHT_FIGURES) return false;
    return memcmp(record->copy, &night, sizeof night) == 0;
}

static bool new_view(int32_t night, night_view *view) {
    money_sales_night_figures fixed;
    money_sales_hour hour;
    const kit_record *record = NULL;
    for (uint32_t index = 0; index < KIT_RECORDS && record == NULL; index++) {
        if (is_figures_of(&convert_money_kit_records[index], night)) record = &convert_money_kit_records[index];
    }
    if (record == NULL || record->bytes != sizeof fixed + NIGHT_HOURS * sizeof hour) return false;
    memcpy(&fixed, record->copy, sizeof fixed);
    memset(view, 0, sizeof *view);
    view->night = fixed.night;
    view->source = fixed.source;
    view->final = fixed.final;
    for (uint32_t index = 0; index < NIGHT_HOURS; index++) {
        memcpy(&hour, record->copy + sizeof fixed + index * sizeof hour, sizeof hour);
        view->receipts[index] = hour.receipts;
        view->cents[index] = hour.cents;
    }
    return true;
}

static void t_the_real_money_catalogs_convert(ctest_t *test) {
    CHECK_EQ_I64(test, convert_generated(7, true), CONVERT_OK);
    CHECK(test, convert_money_kit_read() > 0);
    CHECK(test, convert_money_kit_count(MONEY_IMPORTED_CALL) > 0);
    CHECK(test, convert_money_kit_count(MONEY_SALES_RECEIPT_SET) > 0);
    CHECK(test, convert_money_kit_count(MONEY_LEDGER_ENTRY_ADDED) > 0);
    CHECK(test, convert_money_kit_count(POS_ITEM_GONE) + convert_money_kit_count(POS_ITEM_DROPPED) > 0);
    CHECK(test, convert_money_kit_count(BANK_PAYREQ_ADDED) > 0);
    CHECK(test, convert_money_kit_count(MONEY_SALES_NIGHT_FIGURES) > 0);
}

static void t_the_new_figures_equal_the_old_pinned_figures(ctest_t *test) {
    figures_pin pin = {0, 0, 0, 0, 0, 0, 0};
    for (uint64_t seed = 1; seed <= FIGURE_LOGS; seed++) {
        uint32_t count;
        CHECK_EQ_I64(test, convert_generated(seed, false), CONVERT_OK);
        CHECK(test, convert_money_kit_read() > 0);
        count = generated_nights(nights, NIGHTS_MAX);
        CHECK_EQ_I64(test, convert_money_kit_count(MONEY_SALES_NIGHT_FIGURES), (int64_t)count);
        for (uint32_t index = 0; index < count; index++) {
            night_view view;
            CHECK(test, new_view(nights[index], &view));
            figures_add(&pin, &view);
        }
        pin.logs++;
    }
    CHECK_EQ_U64(test, pin.logs, pinned_figures.logs);
    CHECK_EQ_U64(test, pin.nights, pinned_figures.nights);
    CHECK_EQ_U64(test, pin.digest, pinned_figures.digest);
    CHECK_EQ_U64(test, pin.from_receipts, pinned_figures.from_receipts);
    CHECK_EQ_U64(test, pin.from_totals, pinned_figures.from_totals);
    CHECK_EQ_U64(test, pin.finals, pinned_figures.finals);
    CHECK_EQ_U64(test, pin.busy_hours, pinned_figures.busy_hours);
}

CTEST_SUITE("money_convert_real", {"the_real_money_catalogs_convert", t_the_real_money_catalogs_convert},
            {"the_new_figures_equal_the_old_pinned_figures", t_the_new_figures_equal_the_old_pinned_figures})
