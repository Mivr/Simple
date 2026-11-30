#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/joint/tests/icjoint.h"

enum { BAR_ONE = 21, BAR_TWO = 22, CARD_OTHER_TYPE = 4, TIP_SCALE = 100000000 };

static int32_t magnitude(int64_t value) { return (int32_t)(value < 0 ? -value : value); }

static bool same_text(core_str_t text, const char *expected) { return core_str_eq(text, core_str_from_cstr(expected)); }

static uint8_t sale_of(const ij_item_t *item) {
    if (item->deleted) return POS_SALE_DELETED;
    return item->forbid != 0 ? POS_SALE_RETIRED : POS_SALE_ON;
}

static bool values_match(const ij_item_t *item, const pos_view_t *view) {
    if (view->price_cents != item->price_cents || view->tax_group != item->tax_group || view->unit != item->unit) {
        return false;
    }
    if (view->n_groups != item->n_groups) return false;
    for (uint8_t index = 0; index < item->n_groups; index++) {
        if (view->groups[index] != item->groups[index]) return false;
    }
    return same_text(view->name, item->name) && same_text(view->inv, item->inv) && view->sale == sale_of(item);
}

static bool item_matches(const ij_item_t *item) {
    pos_view_t view;
    uint32_t key = pos_key_of_pos_id(ij_catalog(), item->ident);
    if (key == 0 || !pos_view(ij_catalog(), key, &view)) return false;
    if (item->removed) return view.sale == POS_SALE_GONE;
    return values_match(item, &view);
}

size_t ij_items_not_on_pos(void) {
    size_t count = 0;
    for (size_t index = 0; index < ij_pos.n_items; index++) {
        const ij_item_t *item = &ij_pos.items[index];
        pos_view_t view;
        if (item->removed || item->deleted) continue;
        if (!pos_view(ij_catalog(), ij_key_of(item->ident), &view) || view.sync != POS_SYNC_ON_POS) count++;
    }
    return count;
}

size_t ij_item_mismatches(void) {
    size_t wrong = 0;
    for (size_t index = 0; index < ij_pos.n_items; index++) wrong += item_matches(&ij_pos.items[index]) ? 0u : 1u;
    for (size_t index = 0; index < ij_pos.n_groups; index++) {
        const ij_group_t *group = &ij_pos.groups[index];
        if (group->removed) continue;
        wrong += same_text(pos_group_name(ij_catalog(), group->ident), group->name) ? 0u : 1u;
    }
    return wrong + (ij_catalog()->n_items == ij_pos.n_items ? 0u : 1u);
}

static uint8_t register_of(uint32_t ident) {
    if (ident == IJ_DOOR_REGISTER) return SALES_REG_DOOR;
    return ident == BAR_ONE || ident == BAR_TWO ? SALES_REG_BAR : SALES_REG_OTHER;
}

static void pay_split(const ij_receipt_t *receipt, sales_kept_t *out) {
    for (uint8_t index = 0; index < receipt->n_pays; index++) {
        int32_t cents = magnitude(receipt->pays[index].cents);
        uint32_t type = receipt->pays[index].pay_type;
        if (type == IJ_CASH_TYPE)
            out->cash_cents += cents;
        else if (type == IJ_CARD_TYPE || type == CARD_OTHER_TYPE)
            out->card_cents += cents;
        else
            out->other_cents += cents;
    }
}

static int32_t tip_of(const ij_receipt_t *receipt) {
    int64_t tip = 0;
    for (uint8_t index = 0; index < receipt->n_lines; index++) {
        const ij_line_t *line = &receipt->lines[index];
        if (line->deleted || strcmp(line->inv, "TIP-1") != 0) continue;
        tip += magnitude(line->quantity5 * line->price5 / TIP_SCALE);
    }
    return (int32_t)tip;
}

static sales_kept_t expected_of(const ij_receipt_t *receipt) {
    sales_kept_t kept;
    memset(&kept, 0, sizeof kept);
    kept.receipt = receipt->ident;
    kept.reg = register_of(receipt->register_id);
    kept.kind = receipt->refund ? SALES_KIND_REFUND : SALES_KIND_SALE;
    kept.night = eutime_night(
        receipt->complete_utc > 0 && receipt->status != IJ_OP_OPEN ? receipt->complete_utc : receipt->create_utc,
        CLUB_UTC_OFFSET_S);
    if (receipt->status == IJ_OP_DELETED) {
        kept.status = SALES_STATUS_VOID;
    } else if (receipt->status == IJ_OP_OPEN) {
        kept.status = SALES_STATUS_OPEN;
        for (uint8_t index = 0; index < receipt->n_pays; index++) kept.other_cents += receipt->pays[index].cents;
        kept.other_cents = magnitude(kept.other_cents);
    } else {
        kept.status = SALES_STATUS_COMPLETE;
        pay_split(receipt, &kept);
        kept.tip_cents = tip_of(receipt);
    }
    return kept;
}

static bool receipt_matches(const ij_receipt_t *receipt) {
    sales_kept_t expected = expected_of(receipt);
    const sales_kept_t *kept = sales_receipt(ij_sales(), receipt->ident);
    return kept != NULL && kept->night == expected.night && kept->cash_cents == expected.cash_cents &&
           kept->card_cents == expected.card_cents && kept->other_cents == expected.other_cents &&
           kept->tip_cents == expected.tip_cents && kept->reg == expected.reg && kept->status == expected.status &&
           kept->kind == expected.kind;
}

size_t ij_receipt_mismatches(void) {
    size_t wrong = 0;
    for (size_t index = 0; index < ij_pos.n_receipts; index++) {
        wrong += receipt_matches(&ij_pos.receipts[index]) ? 0u : 1u;
    }
    return wrong + (ij_sales()->n_kept == ij_pos.n_receipts ? 0u : 1u);
}
