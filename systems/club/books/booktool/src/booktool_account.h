#ifndef BOOKTOOL_SRC_ACCOUNT_H
#define BOOKTOOL_SRC_ACCOUNT_H

#include "systems/club/books/booktool/src/booktool_internal.h"

typedef struct {
    uint8_t account;
    bool has_label;
    bool has_kind;
    bool has_currency;
    bool has_iban;
    bool has_opened;
    bool has_closed;
    bankbook_account_t record;
} booktool_account_args_t;

bool booktool_account_args(const booktool_run_t *run, const json_value_t *args, booktool_account_args_t *out,
                           core_buf_t *text);
int32_t booktool_first_outside(const bankbook_slice_t *book, const bankbook_account_t *days);
#endif
