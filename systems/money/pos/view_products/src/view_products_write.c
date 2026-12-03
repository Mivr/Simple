#include <stdint.h>

#include "systems/money/pos/view_products/src/view_products_glue.h"

void view_products_fill_changed(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    rows_literal(builder, "Requested; not yet on the POS.");
    view_products_put_key_row(builder, held, held->answered->key);
}

void view_products_fill_unchanged(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    rows_literal(builder, "Unchanged; the product already reads so.");
    view_products_put_key_row(builder, held, held->answered->key);
}

void view_products_fill_dropped(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    rows_literal(builder, "Removed; the POS had refused to add it, so it never reached the POS.");
}

void view_products_fill_refused(rows *builder, const void *subject) {
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_HEAD);
    rows_literal(builder, "Refused: ");
    view_products_put_refusal(builder, subject);
}

void view_products_fill_text(rows *builder, const void *subject) {
    const view_products_subject *held = subject;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_TEXT);
    rows_text(builder, VIEW_PRODUCTS_KEY_TEXT, held->text);
}

void view_products_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_PRODUCTS_SHAPE_TEXT);
    rows_literal(builder, "the catalog is not available");
}
