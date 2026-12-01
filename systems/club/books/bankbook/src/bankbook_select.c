#include "systems/club/books/bankbook/bankbook.h"

const bankbook_account_t *bankbook_account(const bankbook_slice_t *slice, uint8_t account) {
    (void)slice;
    (void)account;
    return NULL;
}

size_t bankbook_accounts(const bankbook_slice_t *slice, const bankbook_account_t **out, size_t cap) {
    (void)slice;
    (void)out;
    (void)cap;
    return 0;
}

uint8_t bankbook_account_by_label(const bankbook_slice_t *slice, core_str_t label) {
    (void)slice;
    (void)label;
    return 0;
}

bool bankbook_active(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day) {
    (void)slice;
    (void)account;
    (void)from_day;
    (void)to_day;
    return false;
}

const bankbook_statement_t *bankbook_statement(const bankbook_slice_t *slice, uint16_t statement) {
    (void)slice;
    (void)statement;
    return NULL;
}

size_t bankbook_statements_of(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day,
                              uint16_t *out, size_t cap) {
    (void)slice;
    (void)account;
    (void)from_day;
    (void)to_day;
    (void)out;
    (void)cap;
    return 0;
}

bool bankbook_statement_done(const bankbook_slice_t *slice, uint16_t statement, uint32_t *lines, int64_t *sum) {
    (void)slice;
    (void)statement;
    (void)lines;
    (void)sum;
    return false;
}

bool bankbook_coverage(const bankbook_slice_t *slice, uint8_t account, int32_t month_day, bankbook_coverage_t *out) {
    (void)slice;
    (void)account;
    (void)month_day;
    (void)out;
    return false;
}

bool bankbook_space(const bankbook_slice_t *slice, bankbook_space_t *out) {
    (void)slice;
    (void)out;
    return false;
}
