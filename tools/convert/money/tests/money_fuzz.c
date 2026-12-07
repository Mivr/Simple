#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/catalog/money_catalog.h"
#include "tools/convert/money/tests/money_fuzz_checks.h"
#include "tools/convert/money/tests/money_fuzz_gen.h"
#include "tools/convert/money/tests/money_kit.h"
#include "tools/convert/money/tests/money_generated.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void preset(const uint8_t *data, size_t size) {
    uint8_t choice;
    uint32_t room;
    if (size % FUZZ_CHUNK < 2) return;
    choice = data[size - 1u];
    room = (uint32_t)data[size - 2u] * 4u;
    if (choice % 4u == 1u) convert_money_kit_money.ledger.ledger.pool_used = LEDGER_SHARED_TEXT_POOL - room;
    if (choice % 4u == 2u) convert_money_kit_money.bank.bank.reasons_used = MONEY_BANK_REASON_POOL_BYTES - room;
    if (choice % 4u == 3u) convert_money_kit_money.reasons.reasons.used = PAYREQ_REASON_POOL_BYTES - room;
}

static bool figures_of(int32_t night) {
    for (uint32_t index = 0; index < KIT_RECORDS; index++) {
        const kit_record *record = &convert_money_kit_records[index];
        if (record->type != RAWFILE_EVENT || record->system != KIT_MONEY + 1u) continue;
        if (record->head.kind == MONEY_SALES_NIGHT_FIGURES && memcmp(record->copy, &night, sizeof night) == 0) return true;
    }
    return false;
}

static void check_figures(void) {
    static int32_t nights[NIGHTS_MAX];
    uint32_t count;
    convert_money_fuzz_require(convert_money_kit_count(MONEY_SALES_NIGHT_FIGURES) == (int)convert_money_kit_money.nights.count);
    if (convert_money_fuzz_generated.raw_used) return;
    count = generated_nights(nights, NIGHTS_MAX);
    convert_money_fuzz_require(count == convert_money_kit_money.nights.count);
    for (uint32_t index = 0; index < count; index++) convert_money_fuzz_require(figures_of(nights[index]));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    convert_report report;
    convert_rc result;
    bool full;
    int count;
    convert_money_fuzz_require(convert_money_kit_reset());
    convert_money_kit_use_group(KIT_FUZZ_GROUP_BYTES);
    preset(data, size);
    convert_money_fuzz_generate(data, size);
    full = fuzz_full_path(data, size);
    result = full ? convert_money_kit_convert(&report) : convert_money_kit_direct_convert(&report);
    fuzz_check_result(result, &report, convert_money_fuzz_generated.raw_used, convert_money_fuzz_generated.must_stop);
    if (result != CONVERT_OK) return 0;
    count = full ? convert_money_kit_read() : convert_money_kit_direct_read();
    convert_money_fuzz_require(full ? count > 0 : count >= 0);
    convert_money_fuzz_require(convert_money_kit_fuzz_fits(&report, count));
    fuzz_check_pools(convert_money_fuzz_generated.raw_used);
    fuzz_check_records(convert_money_fuzz_generated.declared, FUZZ_ENTRIES, convert_money_fuzz_generated.raw_used);
    if (full) check_figures();
    return 0;
}
