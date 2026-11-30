#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivawire/vivawire.h"

enum { ARENA_BYTES = 65536, SMALL_ARENA_BYTES = 9000, HEADER_BYTES = 6, NOW_UTC = 1796032800, MARK_UTC = 1795946400 };

static const uint16_t statuses[] = {200, 200, 200, 200, 204, 400, 401, 403, 429, 500};

static _Alignas(64) unsigned char g_arena[ARENA_BYTES];
static viva_session_t g_session;
static uint16_t g_op;
static size_t g_commands;
static size_t g_fail_at;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool fine) {
    if (!fine) abort();
}

static const ev_type_t *row_of(uint16_t type) {
    size_t index;
    for (index = 0; index < cardpay_n_types; index++) {
        if (cardpay_types[index].id == type) return &cardpay_types[index];
    }
    for (index = 0; index < wallet_n_types; index++) {
        if (wallet_types[index].id == type) return &wallet_types[index];
    }
    return NULL;
}

static bool allowed(uint16_t type) {
    if (g_op == VIVA_OP_SALES) return type == CARDPAY_PUT_SALE || type == CARDPAY_PUT_TAKEN_UP_TO;
    if (g_op == VIVA_OP_WALLETS) return type == WALLET_PUT_BALANCE;
    if (g_op == VIVA_OP_BENEFICIARIES) return type == WALLET_PUT_BENEFICIARY || type == WALLET_PUT_BENEFICIARY_NAME;
    return g_op == VIVA_OP_ACCOUNT_TXNS && type == WALLET_PUT_TXN;
}

static bool nonzero(const uint8_t *bytes, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (bytes[index] != 0) return true;
    }
    return false;
}

static void check_sale(const uint8_t *payload) {
    cardpay_sale_t sale;
    int64_t amount;
    memcpy(&sale, payload, sizeof sale);
    amount = sale.amount_cents < 0 ? -(int64_t)sale.amount_cents : sale.amount_cents;
    require(nonzero(sale.sale_id, sizeof sale.sale_id) && sale.status >= 1 && sale.status <= 7);
    require((sale.flags & ~(CARDPAY_FLAG_TILL | CARDPAY_FLAG_HAS_PARENT)) == 0 && sale.reserved == 0);
    require(sale.ins_utc > 0 && sale.night == eutime_night(sale.ins_utc, CLUB_UTC_OFFSET_S));
    require(sale.night >= CARDPAY_NIGHT_MIN && sale.night <= CARDPAY_NIGHT_MAX);
    require(amount <= CARDPAY_SALE_MAX_CENTS && sale.tip_cents >= 0 && sale.tip_cents <= amount);
    require(sale.commission_cents >= 0 && sale.commission_cents <= CARDPAY_SALE_MAX_CENTS);
}

static bool within(int64_t cents) {
    return cents <= WALLET_BALANCE_MAX_CENTS && cents >= -(int64_t)WALLET_BALANCE_MAX_CENTS;
}

static void check_balance(const uint8_t *payload) {
    wallet_balance_t balance;
    memcpy(&balance, payload, sizeof balance);
    require(balance.wallet > 0 && balance.wallet <= INT64_MAX && balance.currency >= 1 && balance.currency <= 999);
    require(balance.primary <= 1 && !nonzero(balance.reserved, sizeof balance.reserved));
    require(within(balance.amount_cents) && within(balance.available_cents) && within(balance.overdraft_cents));
    require(balance.changed_utc == NOW_UTC);
}

static void check_payee(const uint8_t *payload) {
    wallet_beneficiary_t payee;
    memcpy(&payee, payload, sizeof payee);
    require((payee.flags & ~WALLET_BENEFICIARY_ARCHIVED) == 0 && payee.currency <= 999);
    require(!nonzero(payee.reserved, sizeof payee.reserved));
    if (!nonzero(payee.account, sizeof payee.account)) {
        require(payee.iban_len == 0 && payee.flags == 0);
        return;
    }
    require(payee.iban_len >= WALLET_IBAN_MIN && payee.iban_len <= WALLET_IBAN_MAX);
    require(memcmp(payee.account, payee.prev_account, sizeof payee.account) > 0);
}

static void check_name(const uint8_t *payload) {
    wallet_name_t name;
    size_t index;
    memcpy(&name, payload, sizeof name);
    require(nonzero(name.account, sizeof name.account) && name.len <= WALLET_NAME_MAX && name.reserved == 0);
    require((name.field == WALLET_NAME_BENEFICIARY || name.field == WALLET_NAME_FRIENDLY) && name.flags <= 1);
    for (index = 0; index < WALLET_NAME_MAX; index++) {
        require(index < name.len ? (unsigned char)name.text[index] >= 0x20 : name.text[index] == 0);
    }
}

static void check_txn(const uint8_t *payload) {
    wallet_txn_t txn;
    memcpy(&txn, payload, sizeof txn);
    require(nonzero(txn.txn_id, sizeof txn.txn_id) && txn.created_utc > 0 && txn.wallet > 0);
    require(txn.text_len <= WALLET_TXN_TEXT_MAX && within(txn.amount_cents) && within(txn.balance_after_cents));
}

static void check_payload(uint16_t type, const uint8_t *payload) {
    cardpay_taken_up_to_t mark;
    if (type == CARDPAY_PUT_SALE) check_sale(payload);
    if (type == WALLET_PUT_BALANCE) check_balance(payload);
    if (type == WALLET_PUT_BENEFICIARY) check_payee(payload);
    if (type == WALLET_PUT_BENEFICIARY_NAME) check_name(payload);
    if (type == WALLET_PUT_TXN) check_txn(payload);
    if (type != CARDPAY_PUT_TAKEN_UP_TO) return;
    memcpy(&mark, payload, sizeof mark);
    require(mark.up_to_utc > 0);
}

static bool record(void *ctx, const ev_t *command) {
    const ev_type_t *row = row_of(command->h.type);
    uint8_t payload[EV_PAYLOAD_BYTES];
    (void)ctx;
    require(row != NULL && allowed(command->h.type) && row->cls == EV_EPHEMERAL);
    require(ev_get(command, row, payload, row->payload));
    check_payload(command->h.type, payload);
    if (g_commands == g_fail_at) return false;
    g_commands++;
    return true;
}

static void shape_session(const uint8_t *data) {
    memset(&g_session, 0, sizeof g_session);
    g_session.sent = (uint8_t)(data[2] % 3);
    g_session.token_state = (uint8_t)((data[2] >> 2) & 1);
    g_session.n_terminals = (uint8_t)((data[2] >> 3) % 20);
    g_session.terminals[0] = 16000001;
    g_session.terminals[3] = data[3];
    g_session.window_from_utc = (data[2] & 0x80) != 0 ? 0 : MARK_UTC - 86400;
    g_session.window_to_utc = MARK_UTC;
    g_session.token_len = (uint16_t)(data[4] * 17);
    memset(g_session.token, 'q', sizeof g_session.token);
}

static viva_arg_t shape_arg(const uint8_t *data) {
    viva_arg_t arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = NOW_UTC;
    arg.from_utc = (data[3] & 1) != 0 ? 0 : MARK_UTC - 86400;
    arg.to_utc = MARK_UTC;
    arg.flags = (uint32_t)((data[3] >> 1) & 3);
    arg.mark_utc = (data[3] & 8) != 0 ? MARK_UTC : 0;
    arg.page = 1u + (data[3] >> 5);
    return arg;
}

static club_net_wanted_t shape_wanted(const uint8_t *data, const viva_arg_t *arg) {
    club_net_wanted_t wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = (data[0] & 0x40) != 0 ? (uint8_t)(data[0] & 7) : CLUB_ADAPTER_VIVA;
    wanted.op = (data[0] & 0x80) != 0 ? (uint16_t)(data[0] % 6) : (uint16_t)(1 + data[0] % 4);
    wanted.call = 9;
    memcpy(wanted.arg, arg, sizeof *arg);
    return wanted;
}

static void check_done(club_net_outcome_t outcome, const uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]) {
    viva_done_t done;
    memcpy(&done, done_arg, sizeof done);
    require(done.answer >= VIVA_ANSWER_DATA && done.answer <= VIVA_ANSWER_MALFORMED);
    require(!nonzero(done.reserved, sizeof done.reserved) && (done.flags & ~7u) == 0);
    if (done.answer == VIVA_ANSWER_DATA || done.answer == VIVA_ANSWER_TOKEN || done.answer == VIVA_ANSWER_END) {
        require(outcome == CLUB_NET_OK);
    }
    if (done.answer == VIVA_ANSWER_API_ERROR) require(outcome == CLUB_NET_REFUSED);
    if (done.answer == VIVA_ANSWER_MALFORMED) require(outcome == CLUB_NET_BAD_ANSWER);
    if (done.answer != VIVA_ANSWER_DATA && done.answer != VIVA_ANSWER_MALFORMED) require(g_commands == 0);
    if (done.answer == VIVA_ANSWER_TOKEN) require(g_session.token_state == VIVA_TOKEN_OPEN);
    require(done.put <= g_commands || done.answer == VIVA_ANSWER_MALFORMED);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    club_commands_t out = {NULL, record};
    club_net_wanted_t wanted;
    viva_arg_t arg;
    core_arena_t arena;
    core_str_t body;
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    club_net_outcome_t outcome;
    if (size < HEADER_BYTES) return 0;
    shape_session(data);
    arg = shape_arg(data);
    wanted = shape_wanted(data, &arg);
    g_op = wanted.op;
    g_commands = 0;
    g_fail_at = (data[5] & 0x80) != 0 ? (size_t)(data[5] & 0x7F) : SIZE_MAX;
    require(core_arena_init(&arena, g_arena, (data[3] & 0x10) != 0 ? SMALL_ARENA_BYTES : ARENA_BYTES));
    body.ptr = (const char *)data + HEADER_BYTES;
    body.len = size - HEADER_BYTES;
    memset(done, 0xCD, sizeof done);
    outcome = viva_parse(&g_session, &wanted, statuses[data[1] % 10], body, &arena, &out, done);
    check_done(outcome, done);
    require(core_arena_used(&arena) == 0);
    return 0;
}
