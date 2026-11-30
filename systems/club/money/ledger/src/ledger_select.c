#include "systems/club/money/ledger/ledger.h"

const ledger_record_t *ledger_entry(const ledger_slice_t *ledger, uint32_t entry) {
    (void)ledger;
    (void)entry;
    return NULL;
}

const ledger_count_t *ledger_count(const ledger_slice_t *ledger, uint32_t count) {
    (void)ledger;
    (void)count;
    return NULL;
}

const ledger_void_record_t *ledger_void(const ledger_slice_t *ledger, uint32_t entry) {
    (void)ledger;
    (void)entry;
    return NULL;
}

uint32_t ledger_replaced_entry(const ledger_slice_t *ledger, uint32_t entry) {
    (void)ledger;
    (void)entry;
    return 0;
}

uint32_t ledger_corrected_count(const ledger_slice_t *ledger, uint32_t entry) {
    (void)ledger;
    (void)entry;
    return 0;
}

uint32_t ledger_imported_entry(const ledger_slice_t *ledger, int32_t night, uint32_t import_key) {
    (void)ledger;
    (void)night;
    (void)import_key;
    return 0;
}

uint32_t ledger_imported_count(const ledger_slice_t *ledger, int32_t night, uint32_t import_key) {
    (void)ledger;
    (void)night;
    (void)import_key;
    return 0;
}

int64_t ledger_balance(const ledger_slice_t *ledger) {
    (void)ledger;
    return 0;
}

int64_t ledger_balance_after(const ledger_slice_t *ledger, int32_t night) {
    (void)ledger;
    (void)night;
    return 0;
}

int32_t ledger_last_night(const ledger_slice_t *ledger) {
    (void)ledger;
    return 0;
}

size_t ledger_lines(const ledger_slice_t *ledger, const ledger_filter_t *filter, size_t skip, ledger_view_t *out,
                    size_t cap, size_t *matched) {
    (void)ledger;
    (void)filter;
    (void)skip;
    (void)out;
    (void)cap;
    if (matched != NULL) *matched = 0;
    return 0;
}
