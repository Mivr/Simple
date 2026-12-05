#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthcheck/src/monthcheck_inner.h"

uint32_t monthcheck_accounts_used(const bankbook_book *bank) {
    return bank->n_accounts < BOOKS_ACCOUNTS_MAX ? bank->n_accounts : BOOKS_ACCOUNTS_MAX;
}

uint32_t monthcheck_lines_used(const bankbook_book *bank) {
    return bank->n_lines < BOOKS_LINES_MAX ? bank->n_lines : BOOKS_LINES_MAX;
}

bool monthcheck_active(const bankbook_book *bank, uint32_t account, int32_t from_day, int32_t to_day) {
    bankbook_range range = {.account = (uint8_t)account, .from_day = from_day, .to_day = to_day};
    return account <= BOOKS_ACCOUNTS_MAX && bankbook_active(bank, &range);
}

recon_line monthcheck_recon_line(const bankbook_book *bank, uint32_t line) {
    const books_bankbook_line_set *held = bankbook_line_of(bank, line);
    recon_line result;
    int64_t euro = 0;
    memset(&result, 0, sizeof result);
    if (held == NULL) return result;
    result.line = line;
    result.known = 1;
    result.booked_day = held->booked_day;
    result.voided = held->void_reason != 0 ? 1u : 0u;
    result.has_euro = bankbook_line_euro(bank, line, &euro) ? 1u : 0u;
    result.euro_cents = euro;
    return result;
}
