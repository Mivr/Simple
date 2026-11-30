#include <string.h>

#include "systems/club/bank/wallet/src/wallet_internal.h"

static void emit_gone(const wallet_ctx_t *ctx, const wallet_payee_t *payee) {
    wallet_beneficiary_t gone;
    memset(&gone, 0, sizeof gone);
    memcpy(gone.account, payee->account, CLUB_ID_BYTES);
    memcpy(gone.iban, payee->iban, sizeof gone.iban);
    gone.iban_len = payee->iban_len;
    gone.flags = (uint8_t)((payee->flags & WALLET_BENEFICIARY_ARCHIVED) | WALLET_BENEFICIARY_GONE);
    gone.currency = payee->currency;
    wallet_emit(ctx, WALLET_BENEFICIARY_SET, &gone, sizeof gone);
}

static void mark_gone_between(const wallet_ctx_t *ctx, const uint8_t *above, const uint8_t *below) {
    const wallet_payee_t *payee;
    uint32_t used = wallet_payees_used(ctx->wallet);
    uint32_t marked = 0;
    uint32_t index;
    for (index = 0; index < used && marked < WALLET_GONE_PER_COMMAND; index++) {
        payee = &ctx->wallet->payees[index];
        if (below != NULL && wallet_id_order(payee->account, below) >= 0) return;
        if ((payee->flags & WALLET_BENEFICIARY_GONE) != 0 || wallet_id_order(payee->account, above) <= 0) continue;
        emit_gone(ctx, payee);
        marked++;
    }
}

static bool payee_same(const wallet_payee_t *payee, const wallet_beneficiary_t *beneficiary) {
    if ((payee->flags & WALLET_BENEFICIARY_GONE) != 0) return false;
    if ((payee->flags & WALLET_BENEFICIARY_ARCHIVED) != (beneficiary->flags & WALLET_BENEFICIARY_ARCHIVED)) {
        return false;
    }
    return payee->currency == beneficiary->currency && payee->iban_len == beneficiary->iban_len &&
           memcmp(payee->iban, beneficiary->iban, sizeof payee->iban) == 0;
}

static void put_one(const wallet_ctx_t *ctx, const wallet_beneficiary_t *beneficiary) {
    wallet_beneficiary_t fact = *beneficiary;
    uint32_t place = 0;
    if (wallet_find_payee(ctx->wallet, beneficiary->account, &place)) {
        if (payee_same(&ctx->wallet->payees[place], beneficiary)) return;
    } else if (wallet_payees_used(ctx->wallet) >= WALLET_BENEFICIARIES_CAP) {
        wallet_reject(ctx, beneficiary->account, WALLET_REJECT_FULL);
        return;
    }
    memset(fact.prev_account, 0, sizeof fact.prev_account);
    wallet_emit(ctx, WALLET_BENEFICIARY_SET, &fact, sizeof fact);
}

static uint8_t end_marker_problem(const wallet_beneficiary_t *marker) {
    return wallet_bytes_zero(marker->reserved, sizeof marker->reserved) ? WALLET_VALID : WALLET_REJECT_BAD_FIELD;
}

void wallet_react_beneficiary(const wallet_ctx_t *ctx) {
    wallet_beneficiary_t beneficiary;
    uint8_t reason;
    bool end;
    if (!ev_get(ctx->command, wallet_row(WALLET_PUT_BENEFICIARY), &beneficiary, sizeof beneficiary)) return;
    end = wallet_id_zero(beneficiary.account);
    if (end) {
        reason = end_marker_problem(&beneficiary);
    } else {
        reason = wallet_beneficiary_problem(&beneficiary, WALLET_COMMAND_FLAGS);
    }
    if (reason != WALLET_VALID) {
        wallet_reject(ctx, beneficiary.account, reason);
        return;
    }
    mark_gone_between(ctx, beneficiary.prev_account, end ? NULL : beneficiary.account);
    if (!end) put_one(ctx, &beneficiary);
}
