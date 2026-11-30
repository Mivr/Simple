#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/banktool/src/banktool_internal.h"

typedef struct {
    int32_t from_day;
    int32_t to_day;
    bool from_given;
    bool to_given;
    bool with_archived;
} wallet_query_t;

static const char *const wallet_names[] = {"include_archived", "from_date", "to_date"};
static const banktool_noun_t wallets_noun = {"wallet", "wallets"};
static const banktool_noun_t payees_noun = {"saved beneficiary", "saved beneficiaries"};
static const banktool_noun_t hidden_noun = {"more saved beneficiary not shown.", "more saved beneficiaries not shown."};

static bool wallet_args(const banktool_run_t *run, const json_value_t *args, wallet_query_t *query, core_buf_t *text) {
    banktool_arg_t from_arg, to_arg;
    query->from_day = BANKTOOL_FIRST_DAY;
    query->to_day = run->today;
    if (!banktool_args_object(args, text)) return false;
    if (!banktool_args_known(args, wallet_names, sizeof wallet_names / sizeof wallet_names[0], text)) return false;
    if (!banktool_arg_flag(args, "include_archived", &query->with_archived, text)) return false;
    from_arg = banktool_arg_date(args, "from_date", &query->from_day, text);
    if (from_arg == BANKTOOL_ARG_BAD) return false;
    to_arg = banktool_arg_date(args, "to_date", &query->to_day, text);
    if (to_arg == BANKTOOL_ARG_BAD) return false;
    query->from_given = from_arg == BANKTOOL_ARG_GIVEN;
    query->to_given = to_arg == BANKTOOL_ARG_GIVEN;
    if (query->to_day >= query->from_day) return true;
    return banktool_fail(text, "to_date: must not be before from_date.");
}

static void put_money(core_buf_t *text, int64_t cents, uint16_t currency) {
    if (currency == BANKTOOL_CURRENCY_EUR) {
        banktool_put_cents(text, cents);
    } else {
        banktool_put_amount(text, cents);
    }
}

static void put_wallet_kind(core_buf_t *text, const wallet_balance_t *balance) {
    banktool_put(text, balance->primary != 0 ? " (primary, " : " (");
    if (balance->currency == BANKTOOL_CURRENCY_EUR) {
        banktool_put(text, "EUR");
    } else {
        banktool_put(text, "currency ");
        banktool_put_u64(text, balance->currency);
    }
    banktool_put(text, "): balance ");
}

static void put_balance(core_buf_t *text, const wallet_balance_t *balance) {
    banktool_put(text, "Wallet ");
    banktool_put_u64(text, balance->wallet);
    put_wallet_kind(text, balance);
    put_money(text, balance->amount_cents, balance->currency);
    banktool_put(text, ", available ");
    put_money(text, balance->available_cents, balance->currency);
    if (balance->overdraft_cents != 0) {
        banktool_put(text, ", overdraft ");
        put_money(text, balance->overdraft_cents, balance->currency);
    }
    banktool_put(text, "; as of ");
    banktool_put_time(text, balance->changed_utc);
    banktool_put_line(text, ".");
}

static void put_text_or_dash(core_buf_t *text, core_str_t value) {
    if (value.len == 0) {
        banktool_put(text, "-");
        return;
    }
    banktool_put_str(text, value);
}

static void put_payee_line(core_buf_t *text, const wallet_payee_t *payee) {
    banktool_put(text, "- beneficiary_id ");
    banktool_put_account(text, payee->account);
    banktool_put(text, " | ");
    put_text_or_dash(text, wallet_payee_friendly(payee));
    banktool_put(text, " | ");
    put_text_or_dash(text, wallet_payee_name(payee));
    banktool_put(text, " | IBAN ");
    banktool_put_str(text, wallet_payee_iban(payee));
    if ((payee->flags & WALLET_BENEFICIARY_ARCHIVED) != 0) banktool_put(text, " | archived");
    core_buf_put_char(text, '\n');
}

static void put_payees(core_buf_t *text, const banktool_run_t *run, size_t count, size_t limit) {
    size_t position;
    if (count == 0) {
        banktool_put_line(text, "Saved beneficiaries: none.");
        return;
    }
    banktool_put_line(text, "Saved beneficiaries:");
    for (position = 0; position < count; position++) {
        size_t mark = core_buf_len(text);
        put_payee_line(text, run->ctx->payees[position]);
        if (core_buf_len(text) <= limit) continue;
        core_buf_truncate(text, mark);
        banktool_put_count(text, count - position, hidden_noun);
        core_buf_put_char(text, '\n');
        return;
    }
}

static uint16_t currency_of(const banktool_run_t *run, size_t n_wallets, uint64_t wallet) {
    size_t position;
    for (position = 0; position < n_wallets; position++) {
        if (run->ctx->balances[position]->wallet == wallet) return run->ctx->balances[position]->currency;
    }
    return BANKTOOL_CURRENCY_EUR;
}

static void put_txn(core_buf_t *text, const wallet_txn_t *txn, uint16_t currency) {
    core_str_t note = {txn->text, txn->text_len <= WALLET_TXN_TEXT_MAX ? txn->text_len : WALLET_TXN_TEXT_MAX};
    banktool_put(text, "- ");
    banktool_put_time(text, txn->created_utc);
    banktool_put(text, txn->amount_cents < 0 ? " -" : " +");
    put_money(text, txn->amount_cents < 0 ? -txn->amount_cents : txn->amount_cents, currency);
    banktool_put(text, " | balance after ");
    put_money(text, txn->balance_after_cents, currency);
    banktool_put(text, " | type ");
    banktool_put_u64(text, txn->type);
    core_buf_put_char(text, '/');
    banktool_put_u64(text, txn->subtype);
    banktool_put(text, " | ");
    put_text_or_dash(text, note);
    banktool_put(text, " | id ");
    banktool_put_uuid(text, txn->txn_id);
    core_buf_put_char(text, '\n');
}

static int64_t day_start_utc(int32_t day) {
    return eutime_local_to_utc(day, 0, CLUB_UTC_OFFSET_S);
}

static size_t find_txns(banktool_run_t *run, const wallet_query_t *query) {
    int64_t from_utc = query->from_given ? day_start_utc(query->from_day) : 0;
    int64_t to_utc = query->to_given ? day_start_utc(query->to_day + 1) : INT64_MAX;
    return wallet_txns_between(run->wallet, from_utc, to_utc, run->ctx->txns, BANKTOOL_TXNS_SHOWN);
}

static int32_t shown_from(const banktool_run_t *run, const wallet_query_t *query, size_t count) {
    if (query->from_given) return query->from_day;
    if (count == 0) return query->to_day;
    return eutime_local_day(run->ctx->txns[count - 1u]->created_utc, CLUB_UTC_OFFSET_S);
}

static void put_txns(core_buf_t *text, banktool_run_t *run, const wallet_query_t *query, size_t n_wallets) {
    size_t count, position;
    if (wallet_txn_count(run->wallet) == 0) {
        banktool_put_line(text, "Wallet transactions: not available yet (Viva has not issued the credentials to read "
                                "them).");
        return;
    }
    count = find_txns(run, query);
    banktool_put(text, "Wallet transactions ");
    banktool_put_date(text, shown_from(run, query, count));
    banktool_put(text, " to ");
    banktool_put_date(text, query->to_day);
    banktool_put(text, ": ");
    banktool_put_u64(text, count);
    banktool_put_line(text, ".");
    for (position = 0; position < count; position++) {
        put_txn(text, run->ctx->txns[position], currency_of(run, n_wallets, run->ctx->txns[position]->wallet));
    }
}

static size_t txns_bytes(core_buf_t *text, banktool_run_t *run, const wallet_query_t *query, size_t n_wallets) {
    size_t mark = core_buf_len(text), bytes;
    put_txns(text, run, query, n_wallets);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static void write_wallet(banktool_run_t *run, const wallet_query_t *query, core_buf_t *text) {
    size_t start = core_buf_len(text), n_wallets, n_payees, position;
    n_wallets = wallet_balances(run->wallet, run->ctx->balances, WALLET_WALLETS_CAP);
    n_payees = wallet_payees(run->wallet, query->with_archived, run->ctx->payees, WALLET_BENEFICIARIES_CAP);
    banktool_put(text, "Viva wallet: ");
    banktool_put_count(text, n_wallets, wallets_noun);
    banktool_put(text, ", ");
    banktool_put_count(text, n_payees, payees_noun);
    banktool_put_line(text, ".");
    for (position = 0; position < n_wallets; position++) put_balance(text, run->ctx->balances[position]);
    put_payees(text, run, n_payees, banktool_limit(start) - txns_bytes(text, run, query, n_wallets));
    put_txns(text, run, query, n_wallets);
}

bool banktool_wallet(banktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    wallet_query_t query;
    if (!wallet_args(run, args, &query, text)) return false;
    if (run->wallet->n_wallets == 0 && run->wallet->n_payees == 0) {
        banktool_put_line(text, "Viva wallet: not read from Viva yet; see get_sync_status.");
        return true;
    }
    write_wallet(run, &query, text);
    return true;
}
