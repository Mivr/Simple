#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

enum { UUID_BYTES = 36, ACCOUNT_BYTES = 40, FIRST_DASH_BEFORE = 4, SECOND_DASH_BEFORE = 6, THIRD_DASH_BEFORE = 8, FOURTH_DASH_BEFORE = 10 };

static const char view_card_hex_digits[] = "0123456789abcdef";

static bool view_card_dash_before(size_t index) {
    return index == FIRST_DASH_BEFORE || index == SECOND_DASH_BEFORE || index == THIRD_DASH_BEFORE ||
           index == FOURTH_DASH_BEFORE;
}

void view_card_put_uuid(rows *builder, const uint8_t identity[BANK_ID_BYTES]) {
    char shown[UUID_BYTES];
    size_t length = 0;
    for (size_t index = 0; index < BANK_ID_BYTES; index++) {
        if (view_card_dash_before(index)) shown[length++] = '-';
        shown[length++] = view_card_hex_digits[identity[index] >> 4];
        shown[length++] = view_card_hex_digits[identity[index] & 0x0Fu];
    }
    rows_text(builder, VIEW_CARD_KEY_ID, (core_str_t){shown, length});
}

void view_card_put_account(rows *builder, const uint8_t account[BANK_ID_BYTES]) {
    char shown[ACCOUNT_BYTES];
    size_t length = wallet_id_to_text(account, shown, sizeof shown);
    rows_text(builder, VIEW_CARD_KEY_ID, (core_str_t){shown, length});
}

void view_card_put_text_or_dash(rows *builder, uint8_t key, core_str_t value) {
    if (value.len == 0) {
        rows_literal(builder, "-");
        return;
    }
    rows_text(builder, key, value);
}
