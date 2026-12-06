#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

void view_card_put_text_or_dash(rows *builder, uint8_t key, core_str_t value) {
    if (value.len == 0) {
        rows_literal(builder, "-");
        return;
    }
    rows_text(builder, key, value);
}
