#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

int64_t view_card_sum(int64_t first, int64_t second) {
    if (second > 0 && first > INT64_MAX - second) return INT64_MAX;
    if (second < 0 && first < INT64_MIN - second) return INT64_MIN;
    return first + second;
}

int64_t view_card_sub(int64_t first, int64_t second) {
    if (second < 0 && first > INT64_MAX + second) return INT64_MAX;
    if (second > 0 && first < INT64_MIN + second) return INT64_MIN;
    return first - second;
}

int64_t view_card_negated(int64_t value) {
    return value == INT64_MIN ? INT64_MAX : -value;
}

void view_card_put_difference(rows *builder, int64_t difference, bool sentence) {
    rows_literal(builder, sentence ? "Difference: " : "difference: ");
    if (difference > 0) {
        rows_literal(builder, "Viva has ");
        words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, difference);
        rows_literal(builder, " more than the receipts");
    } else if (difference < 0) {
        rows_literal(builder, "the receipts have ");
        words_put_euro(builder, VIEW_CARD_KEY_AMOUNT, view_card_negated(difference));
        rows_literal(builder, " more card money than Viva");
    } else {
        rows_literal(builder, "none");
    }
}

uint32_t view_card_budget_after(uint32_t limit, uint32_t first, uint32_t second) {
    uint64_t taken = (uint64_t)first + second;
    return taken >= limit ? 0u : (uint32_t)(limit - taken);
}
