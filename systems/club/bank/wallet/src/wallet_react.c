#include <string.h>

#include "systems/club/bank/wallet/src/wallet_internal.h"

void wallet_emit(const wallet_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes) {
    rx_emit_t *out = ctx->out;
    ev_t fact;
    if (!ev_put(&fact, wallet_row(type), payload, bytes)) return;
    fact.h.corr = ctx->command->h.corr;
    fact.h.mono_ms = ctx->command->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = fact;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void wallet_reject(const wallet_ctx_t *ctx, const uint8_t record[CLUB_ID_BYTES], uint8_t reason) {
    wallet_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    if (record != NULL) memcpy(rejected.record, record, CLUB_ID_BYTES);
    rejected.command = ctx->command->h.type;
    rejected.reason = reason;
    wallet_emit(ctx, WALLET_REJECTED, &rejected, sizeof rejected);
}

static bool balance_same(const wallet_balance_t *stored, const wallet_balance_t *given) {
    return stored->amount_cents == given->amount_cents && stored->available_cents == given->available_cents &&
           stored->overdraft_cents == given->overdraft_cents && stored->currency == given->currency &&
           stored->primary == given->primary;
}

static void react_balance(const wallet_ctx_t *ctx) {
    wallet_balance_t balance;
    uint32_t place = 0;
    uint8_t reason;
    bool known;
    if (!ev_get(ctx->command, wallet_row(WALLET_PUT_BALANCE), &balance, sizeof balance)) return;
    reason = wallet_balance_problem(&balance);
    known = wallet_find_balance(ctx->wallet, balance.wallet, &place);
    if (reason == WALLET_VALID && !known && wallet_wallets_used(ctx->wallet) >= WALLET_WALLETS_CAP) {
        reason = WALLET_REJECT_FULL;
    }
    if (reason != WALLET_VALID) {
        wallet_reject(ctx, NULL, reason);
        return;
    }
    if (known && balance_same(&ctx->wallet->wallets[place], &balance)) return;
    wallet_emit(ctx, WALLET_BALANCE_SET, &balance, sizeof balance);
}

static bool name_same(const wallet_payee_t *payee, const wallet_name_t *name) {
    core_str_t stored = wallet_payee_text(payee, name->field);
    core_str_t given = {name->text, name->len};
    bool friendly = name->field == WALLET_NAME_FRIENDLY;
    uint8_t cut_flag = friendly ? WALLET_BENEFICIARY_FRIENDLY_CUT : WALLET_BENEFICIARY_NAME_CUT;
    bool stored_cut = (payee->flags & cut_flag) != 0;
    bool given_cut = (name->flags & WALLET_NAME_FLAG_CUT) != 0;
    return stored_cut == given_cut && wallet_text_order(stored, given) == 0;
}

static void react_name(const wallet_ctx_t *ctx) {
    wallet_name_t name;
    uint32_t place = 0;
    uint8_t reason;
    if (!ev_get(ctx->command, wallet_row(WALLET_PUT_BENEFICIARY_NAME), &name, sizeof name)) return;
    reason = wallet_name_problem(&name);
    if (reason == WALLET_VALID && !wallet_find_payee(ctx->wallet, name.account, &place)) reason = WALLET_REJECT_UNKNOWN;
    if (reason != WALLET_VALID) {
        wallet_reject(ctx, name.account, reason);
        return;
    }
    if (name_same(&ctx->wallet->payees[place], &name)) return;
    wallet_emit(ctx, WALLET_BENEFICIARY_NAMED, &name, sizeof name);
}

static void react_txn(const wallet_ctx_t *ctx) {
    wallet_txn_t txn;
    uint32_t place = 0;
    uint8_t reason;
    if (!ev_get(ctx->command, wallet_row(WALLET_PUT_TXN), &txn, sizeof txn)) return;
    reason = wallet_txn_problem(&txn);
    if (reason != WALLET_VALID) {
        wallet_reject(ctx, txn.txn_id, reason);
        return;
    }
    if (wallet_find_txn(ctx->wallet, txn.txn_id, &place) && memcmp(&ctx->wallet->txns[place], &txn, sizeof txn) == 0) {
        return;
    }
    wallet_emit(ctx, WALLET_TXN_SET, &txn, sizeof txn);
}

void wallet_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    wallet_ctx_t ctx;
    if (slices == NULL || slices[0] == NULL || event == NULL || out == NULL) return;
    ctx.wallet = slices[0];
    ctx.command = event;
    ctx.out = out;
    switch (event->h.type) {
    case WALLET_PUT_BALANCE: react_balance(&ctx); break;
    case WALLET_PUT_BENEFICIARY: wallet_react_beneficiary(&ctx); break;
    case WALLET_PUT_BENEFICIARY_NAME: react_name(&ctx); break;
    case WALLET_PUT_TXN: react_txn(&ctx); break;
    default: break;
    }
}
