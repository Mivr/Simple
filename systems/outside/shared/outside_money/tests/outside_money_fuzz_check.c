#include <stdlib.h>
#include <string.h>

#include "systems/outside/shared/outside_money/tests/outside_money_fuzz.h"

enum { OPEN_CAP = 9 };

static uint32_t open_state[OUTSIDE_MONEY_KEPT_CAP];
static uint32_t open_model[OUTSIDE_MONEY_KEPT_CAP];

void outside_money_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void seat_pos(outside_money_pos *pos, const uint8_t *header) {
    uint32_t items = header[2] >= 250u ? POS_ITEMS_CAP : header[2] * 3u % (POS_ITEMS_CAP + 1u);
    uint32_t changes = header[3] * 5u % (POS_CHANGES_CAP + 1u);
    uint32_t taken = header[2] % (POS_GROUPS_CAP + 1u);
    for (uint32_t slot = 0; slot < items; slot++) pos->items[slot] = (outside_money_item){.key = slot + 1u, .pos_id = slot};
    for (uint32_t slot = 0; slot < changes; slot++) {
        pos->changes[slot] = (outside_money_change){.change = slot + 1u, .key = slot + 1u, .group = slot % 2u == 0u ? BENCH_HOT : 100u,
                                                    .kind = (uint8_t)(1u + slot % 2u), .state = (uint8_t)(1u + slot % 3u % 2u)};
    }
    for (uint32_t slot = 0; slot < taken; slot++) {
        pos->groups[slot].group = slot == 0 ? BENCH_HOT : 100u + slot;
        pos->categories[slot] = (outside_money_category){.change = slot % 3u == 0u ? 50u + slot : 0u, .kind = POS_CHANGE_UPDATE,
                                                         .state = POS_STATE_WAITING, .flags = (uint8_t)(slot % 8u)};
    }
    pos->n_items = items;
    pos->n_changes = changes;
    pos->n_groups = taken;
}

static void seat_sales(outside_money_sales *sales, const uint8_t *header) {
    uint32_t kept = header[2] * 17u % (OUTSIDE_MONEY_KEPT_CAP + 1u);
    uint32_t held = header[3] * 5u % (OUTSIDE_MONEY_SALES_NIGHTS_CAP + 1u);
    for (uint32_t slot = 0; slot < kept; slot++) {
        sales->kept[slot] = outside_money_bench_receipt(slot + 1u, (uint8_t)(1u + slot % 3u), BENCH_NIGHT);
    }
    for (uint32_t index = 0; index < held; index++) sales->nights[index] = BENCH_NIGHT - 2 + (int32_t)index;
    sales->n_kept = (header[1] & 64u) != 0 ? UINT32_MAX : kept;
    sales->kept_next = (header[1] & 32u) != 0 ? UINT32_MAX - header[2] : kept;
    sales->n_nights = (header[1] & 16u) != 0 ? UINT32_MAX : held;
}

static void seat_bank(outside_money_money *model, const uint8_t *header) {
    uint32_t held = header[3] * 9u % (OUTSIDE_MONEY_CARD_NIGHTS_CAP + 1u);
    uint32_t wallets = header[2] % (OUTSIDE_MONEY_WALLETS_CAP + 1u);
    for (uint32_t index = 0; index < held; index++) model->card.nights[index] = 21180 - (int32_t)held + (int32_t)index;
    for (uint32_t index = 0; index < wallets; index++) {
        model->wallet.wallets[index] = outside_money_bench_balance(index + 1u, index % 2u == 0u ? BENCH_EUR : BENCH_BGN,
                                                                   index == 2u ? 1u : 0u);
    }
    model->card.n_nights = (header[1] & 8u) != 0 ? UINT32_MAX : held;
    model->wallet.n_wallets = (header[1] & 4u) != 0 ? UINT32_MAX : wallets;
}

static void seat_counts(outside_money_money *model, const uint8_t *header) {
    uint32_t top = UINT32_MAX - header[2] % 3u;
    model->pos.n_unapplied = top;
    model->sales.n_rejected = top;
    model->card.n_rejected = top;
    model->wallet.n_rejected = top;
    model->pos.n_items = (header[3] & 1u) != 0 ? 0u : top;
    model->pos.n_groups = (header[3] & 2u) != 0 ? 0u : top;
    model->pos.n_changes = (header[3] & 4u) != 0 ? 0u : top;
    model->sales.taken_up_to_utc = outside_money_fuzz_extreme(header[3]);
    model->card.newest_utc = outside_money_fuzz_extreme(header[2]);
    model->wallet.newest_txn_utc = INT64_MAX;
}

void fuzz_seat(outside_money_money *model, const uint8_t *header) {
    memset(model, 0, sizeof *model);
    if ((header[0] & 2u) != 0) seat_pos(&model->pos, header);
    if ((header[0] & 4u) != 0) seat_sales(&model->sales, header);
    if ((header[0] & 8u) != 0) seat_bank(model, header);
    if ((header[0] & 16u) != 0) seat_counts(model, header);
}

static bool model_holds(const outside_money_pos *pos, uint32_t change, uint32_t *key) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (pos->changes[slot].change != change) continue;
        *key = pos->changes[slot].key;
        return true;
    }
    return false;
}

static void check_changes(const outside_money_money *state, const outside_money_money *model, const uint8_t *bytes) {
    outside_money_change_info info;
    uint32_t after = bytes[0] % 4u == 0u ? UINT32_MAX : bytes[0] % 8u;
    outside_money_fuzz_require(outside_money_next_waiting(state, after) == model_next_waiting(&model->pos, after));
    outside_money_fuzz_require(outside_money_category_next_waiting(state, after) == model_category_next_waiting(&model->pos, after));
    outside_money_fuzz_require(outside_money_next_waiting(state, 0) == model_next_waiting(&model->pos, 0));
    outside_money_fuzz_require(outside_money_category_next_waiting(state, 0) == model_category_next_waiting(&model->pos, 0));
    for (uint32_t change = 1; change <= 6u; change++) {
        uint32_t key = 0;
        bool found = outside_money_change_get(state, change, &info);
        outside_money_fuzz_require(found == model_holds(&model->pos, change, &key));
        outside_money_fuzz_require(!found || (info.change == change && info.inv.len <= POS_INV_BYTES && info.name.len <= POS_NAME_BYTES));
        outside_money_fuzz_require(!found || info.pos_id == model_item_pos_id(&model->pos, key));
    }
}

static void check_pushes(const outside_money_money *state, const outside_money_money *model) {
    outside_money_push push;
    for (uint32_t change = 1; change <= 6u; change++) {
        bool found = outside_money_category_push(state, change, &push);
        bool held = false;
        for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
            held = held || (model->pos.groups[slot].group != 0 && model->pos.categories[slot].change == change);
        }
        outside_money_fuzz_require(found == held);
        outside_money_fuzz_require(!found || (push.change == change && push.name.len <= POS_NAME_BYTES));
    }
}

static void check_money(const outside_money_money *state, const outside_money_money *model, const uint8_t *bytes) {
    size_t cap = (bytes[1] & 128u) != 0 ? OUTSIDE_MONEY_KEPT_CAP : 1u + bytes[1] % OPEN_CAP;
    size_t count = outside_money_open_receipts(state, open_state, cap);
    outside_money_fuzz_require(count == model_open_receipts(&model->sales, open_model, cap));
    outside_money_fuzz_require(count == 0 || memcmp(open_state, open_model, count * sizeof open_state[0]) == 0);
    static const uint16_t currencies[3] = {0, BENCH_BGN, BENCH_EUR};
    for (unsigned index = 0; index < 3u; index++) {
        const bank_wallet_balance *primary = outside_money_wallet_primary(state, currencies[index]);
        outside_money_fuzz_require((primary == NULL ? 0u : primary->wallet) == model_primary(&model->wallet, currencies[index]));
    }
    outside_money_fuzz_require(outside_money_receipt(state, bytes[2] % 8u) == NULL || bytes[2] % 8u != 0u);
}

void outside_money_fuzz_check_reads(const outside_money_money *state, const outside_money_money *model, const uint8_t *bytes) {
    check_changes(state, model, bytes);
    check_pushes(state, model);
    check_money(state, model, bytes);
}
