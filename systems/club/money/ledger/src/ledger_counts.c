#include "systems/club/money/ledger/ledger.h"

uint32_t ledger_last_count(const ledger_slice_t *ledger, int32_t up_to_night) {
    (void)ledger;
    (void)up_to_night;
    return 0;
}

bool ledger_count_view(const ledger_slice_t *ledger, uint32_t count, ledger_count_view_t *out) {
    (void)ledger;
    (void)count;
    (void)out;
    return false;
}

size_t ledger_counts_between(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night, size_t skip,
                             ledger_count_view_t *out, size_t cap, size_t *matched) {
    (void)ledger;
    (void)from_night;
    (void)to_night;
    (void)skip;
    (void)out;
    (void)cap;
    if (matched != NULL) *matched = 0;
    return 0;
}

bool ledger_totals(const ledger_slice_t *ledger, int32_t from_night, int32_t to_night, ledger_totals_t *out) {
    (void)ledger;
    (void)from_night;
    (void)to_night;
    (void)out;
    return false;
}

int64_t ledger_till_cash(const ledger_slice_t *ledger, int32_t night) {
    (void)ledger;
    (void)night;
    return 0;
}

uint32_t ledger_till_entry(const ledger_slice_t *ledger, int32_t night) {
    (void)ledger;
    (void)night;
    return 0;
}
