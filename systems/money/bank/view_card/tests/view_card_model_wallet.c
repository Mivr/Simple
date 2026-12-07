#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/view_card/tests/view_card_model.h"

typedef struct view {
    const model_state *state;
    const bank_answered_card *answered;
    const bank_wallet_balance *balances[WALLET_WALLETS_CAP];
    const wallet_payee *payees[WALLET_PAYEES_CAP];
    const bank_wallet_txn *txns[MODEL_TXNS_SHOWN];
    size_t wallet_count;
    size_t payee_count;
} view;

static void put_money(int64_t cents, uint16_t currency) {
    if (currency == 978) view_card_model_eur(cents);
    else view_card_model_cents(cents);
}

static void put_balance(const bank_wallet_balance *balance) {
    view_card_model_put("Wallet ");
    model_u64(balance->wallet);
    view_card_model_put(balance->primary != 0 ? " (primary, " : " (");
    if (balance->currency == 978) {
        view_card_model_put("EUR");
    } else {
        view_card_model_put("currency ");
        model_u64(balance->currency);
    }
    view_card_model_put("): balance ");
    put_money(balance->amount_cents, balance->currency);
    view_card_model_put(", available ");
    put_money(balance->available_cents, balance->currency);
    if (balance->overdraft_cents != 0) {
        view_card_model_put(", overdraft ");
        put_money(balance->overdraft_cents, balance->currency);
    }
    view_card_model_put("; as of ");
    model_time(balance->changed_utc);
    view_card_model_put(".\n");
}

static void put_dash_or(core_str_t value) {
    if (value.len == 0) view_card_model_put("-");
    else view_card_model_put_bytes(value.ptr, value.len);
}

static void put_payee_line(const wallet_payee *payee) {
    char shown[64];
    size_t length = wallet_id_to_text(payee->account, shown, sizeof shown);
    core_str_t iban = wallet_payee_iban(payee);
    view_card_model_put("- beneficiary_id ");
    view_card_model_put_bytes(shown, length);
    view_card_model_put(" | ");
    put_dash_or(wallet_payee_friendly(payee));
    view_card_model_put(" | ");
    put_dash_or(wallet_payee_name(payee));
    view_card_model_put(" | IBAN ");
    view_card_model_put_bytes(iban.ptr, iban.len);
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != 0) view_card_model_put(" | archived");
    view_card_model_put("\n");
}

static void put_payees(const view *held, size_t limit) {
    if (held->payee_count == 0) {
        view_card_model_put("Saved beneficiaries: none.\n");
        return;
    }
    view_card_model_put("Saved beneficiaries:\n");
    for (size_t position = 0; position < held->payee_count; position++) {
        size_t mark = model_length();
        put_payee_line(held->payees[position]);
        if (model_length() <= limit) continue;
        model_truncate(mark);
        model_count(held->payee_count - position, "more saved beneficiary not shown.", "more saved beneficiaries not shown.");
        view_card_model_put("\n");
        return;
    }
}

static uint16_t currency_of(const view *held, uint64_t wallet) {
    for (size_t position = 0; position < held->wallet_count; position++) {
        if (held->balances[position]->wallet == wallet) return held->balances[position]->currency;
    }
    return 978;
}

static void put_txn(const bank_wallet_txn *txn, uint16_t currency) {
    uint8_t length = txn->text_len <= BANK_TXN_TEXT_MAX ? txn->text_len : BANK_TXN_TEXT_MAX;
    view_card_model_put("- ");
    model_time(txn->created_utc);
    view_card_model_put(txn->amount_cents < 0 ? " " : " +");
    put_money(txn->amount_cents, currency);
    view_card_model_put(" | balance after ");
    put_money(txn->balance_after_cents, currency);
    view_card_model_put(" | type ");
    model_u64(txn->type);
    view_card_model_put("/");
    model_u64(txn->subtype);
    view_card_model_put(" | ");
    put_dash_or((core_str_t){txn->text, length});
    view_card_model_put(" | id ");
    model_uuid(txn->txn_id);
    view_card_model_put("\n");
}

static int64_t day_start(int32_t day) {
    return eutime_local_to_utc(day, 0, 7200);
}

static size_t find_txns(view *held) {
    const bank_answered_card *answered = held->answered;
    wallet_range range = {.from_utc = (answered->dates_given & 1) != 0 ? day_start(answered->from_day) : 0,
                          .to_utc = (answered->dates_given & 2) != 0 ? day_start(answered->to_day + 1) : INT64_MAX};
    return wallet_txns_between(held->state->wallet, &range, held->txns, MODEL_TXNS_SHOWN);
}

static void put_txns(view *held) {
    const bank_answered_card *answered = held->answered;
    size_t count;
    int32_t from;
    if (wallet_txn_count(held->state->wallet) == 0) {
        view_card_model_put("Wallet transactions: not available yet (Viva has not issued the credentials to read them).\n");
        return;
    }
    count = find_txns(held);
    from = answered->from_day;
    if ((answered->dates_given & 1) == 0) {
        int64_t oldest = count == 0 ? 0 : held->txns[count - 1u]->created_utc;
        int64_t last = (int64_t)84005 * 86400;
        oldest = oldest < 0 ? 0 : oldest > last ? last : oldest;
        from = count == 0 ? answered->to_day : eutime_local_day(oldest, 7200);
    }
    view_card_model_put("Wallet transactions ");
    model_date(from);
    view_card_model_put(" to ");
    model_date(answered->to_day);
    view_card_model_put(": ");
    model_u64(count);
    view_card_model_put(".\n");
    for (size_t position = 0; position < count; position++) {
        put_txn(held->txns[position], currency_of(held, held->txns[position]->wallet));
    }
}

static size_t txns_bytes(view *held) {
    size_t mark = model_length();
    size_t bytes;
    put_txns(held);
    bytes = model_length() - mark;
    model_truncate(mark);
    return bytes;
}

void model_wallet(const model_state *state, const bank_answered_card *answered) {
    static view held;
    size_t start = model_length();
    held.state = state;
    held.answered = answered;
    if (state->wallet->n_wallets == 0 && state->wallet->n_payees == 0) {
        view_card_model_put("Viva wallet: not read from Viva yet; see get_sync_status.\n");
        return;
    }
    held.wallet_count = wallet_balances(state->wallet, held.balances, WALLET_WALLETS_CAP);
    held.payee_count = wallet_payees(state->wallet, answered->include_archived != 0, held.payees, WALLET_PAYEES_CAP);
    view_card_model_put("Viva wallet: ");
    model_count(held.wallet_count, "wallet", "wallets");
    view_card_model_put(", ");
    model_count(held.payee_count, "saved beneficiary", "saved beneficiaries");
    view_card_model_put(".\n");
    for (size_t position = 0; position < held.wallet_count; position++) put_balance(held.balances[position]);
    put_payees(&held, model_limit(start) - txns_bytes(&held));
    put_txns(&held);
}
