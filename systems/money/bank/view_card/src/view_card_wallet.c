#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/view_card/src/view_card_glue.h"

static const words_noun view_card_wallets = {"wallet", "wallets"};
static const words_noun view_card_payees = {"saved beneficiary", "saved beneficiaries"};
static const words_noun view_card_hidden = {"more saved beneficiary not shown.", "more saved beneficiaries not shown."};

static void view_card_put_wallet_kind(rows *builder, const bank_wallet_balance *balance) {
    rows_literal(builder, balance->primary != 0 ? " (primary, " : " (");
    if (balance->currency == VIEW_CARD_CURRENCY_EUR) {
        rows_literal(builder, "EUR");
    } else {
        rows_literal(builder, "currency ");
        rows_unsigned(builder, VIEW_CARD_KEY_NUMBER, balance->currency);
    }
    rows_literal(builder, "): balance ");
}

static void view_card_put_balance(rows *builder, const bank_wallet_balance *balance) {
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    rows_literal(builder, "Wallet ");
    rows_unsigned(builder, VIEW_CARD_KEY_ID, balance->wallet);
    view_card_put_wallet_kind(builder, balance);
    view_card_put_money(builder, balance->amount_cents, balance->currency);
    rows_literal(builder, ", available ");
    view_card_put_money(builder, balance->available_cents, balance->currency);
    if (balance->overdraft_cents != 0) {
        rows_literal(builder, ", overdraft ");
        view_card_put_money(builder, balance->overdraft_cents, balance->currency);
    }
    rows_literal(builder, "; as of ");
    words_put_time(builder, VIEW_CARD_KEY_TIME, bank_lines_clamped_moment(balance->changed_utc), VIEW_CARD_UTC_OFFSET_S);
    rows_literal(builder, ".\n");
}

static void view_card_put_payee_line(rows *builder, const wallet_payee *payee) {
    rows_begin(builder, VIEW_CARD_SHAPE_LINE);
    rows_literal(builder, "- beneficiary_id ");
    bank_lines_put_account(builder, payee->account);
    rows_literal(builder, " | ");
    view_card_put_text_or_dash(builder, VIEW_CARD_KEY_NAME, wallet_payee_friendly(payee));
    rows_literal(builder, " | ");
    view_card_put_text_or_dash(builder, VIEW_CARD_KEY_NAME, wallet_payee_name(payee));
    rows_literal(builder, " | IBAN ");
    rows_text(builder, VIEW_CARD_KEY_IBAN, wallet_payee_iban(payee));
    if ((payee->flags & BANK_BENEFICIARY_ARCHIVED) != 0) rows_literal(builder, " | archived");
    rows_literal(builder, "\n");
}

static void view_card_put_payees(rows *builder, const view_card_subject *subject, size_t count, uint32_t limit) {
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    if (count == 0) {
        rows_literal(builder, "Saved beneficiaries: none.\n");
        return;
    }
    rows_literal(builder, "Saved beneficiaries:\n");
    for (size_t position = 0; position < count; position++) {
        rows mark = *builder;
        view_card_put_payee_line(builder, subject->scratch->payees[position]);
        if (rows_shown(builder) <= limit) continue;
        rows_restore(builder, &mark);
        words_put_count(builder, VIEW_CARD_KEY_NUMBER, count - position, &view_card_hidden);
        rows_literal(builder, "\n");
        return;
    }
}

static uint32_t view_card_txns_bytes(rows *builder, const view_card_subject *subject, size_t wallet_count) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    view_card_put_txns(builder, subject, wallet_count);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes;
}

static void view_card_put_book(rows *builder, const view_card_subject *subject) {
    const bank_answered_card *answered = subject->answered;
    view_card_scratch *scratch = subject->scratch;
    uint32_t start = rows_shown(builder);
    size_t wallet_count = wallet_balances(subject->wallet, scratch->balances, WALLET_WALLETS_CAP);
    size_t payee_count = wallet_payees(subject->wallet, answered->include_archived != 0, scratch->payees, WALLET_PAYEES_CAP);
    uint32_t room = view_card_budget_after(bank_lines_limit(start), view_card_txns_bytes(builder, subject, wallet_count), 0);
    rows_begin(builder, VIEW_CARD_SHAPE_HEAD);
    rows_literal(builder, "Viva wallet: ");
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, wallet_count, &view_card_wallets);
    rows_literal(builder, ", ");
    words_put_count(builder, VIEW_CARD_KEY_NUMBER, payee_count, &view_card_payees);
    rows_literal(builder, ".\n");
    for (size_t position = 0; position < wallet_count; position++) view_card_put_balance(builder, scratch->balances[position]);
    view_card_put_payees(builder, subject, payee_count, room);
    view_card_put_txns(builder, subject, wallet_count);
}

void view_card_fill_wallet(rows *builder, const void *subject) {
    const view_card_subject *held = subject;
    if (held->wallet->n_wallets == 0 && held->wallet->n_payees == 0) {
        rows_begin(builder, VIEW_CARD_SHAPE_TEXT);
        rows_literal(builder, "Viva wallet: not read from Viva yet; see get_sync_status.\n");
        return;
    }
    view_card_put_book(builder, held);
}
