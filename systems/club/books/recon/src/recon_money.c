#include "systems/club/books/recon/recon.h"

bool recon_line_matched(const recon_slice_t *recon, const bankbook_slice_t *bankbook, uint32_t line) {
    (void)recon;
    (void)bankbook;
    (void)line;
    return false;
}

bool recon_cash_matched(const recon_slice_t *recon, const ledger_slice_t *ledger, uint32_t entry) {
    (void)recon;
    (void)ledger;
    (void)entry;
    return false;
}

bool recon_transit(const recon_slice_t *recon, const bankbook_slice_t *bankbook, const ledger_slice_t *ledger,
                   int32_t month_day, recon_transit_t *out) {
    (void)recon;
    (void)bankbook;
    (void)ledger;
    (void)month_day;
    (void)out;
    return false;
}

bool recon_month_open_money(const recon_slice_t *recon, const bankbook_slice_t *bankbook, const ledger_slice_t *ledger,
                            int32_t month_day, recon_open_t *out) {
    (void)recon;
    (void)bankbook;
    (void)ledger;
    (void)month_day;
    (void)out;
    return false;
}

bool recon_reason_sum(const recon_slice_t *recon, int32_t month_day, uint8_t reason, uint8_t undocumented,
                      int64_t *sum) {
    (void)recon;
    (void)month_day;
    (void)reason;
    (void)undocumented;
    (void)sum;
    return false;
}
