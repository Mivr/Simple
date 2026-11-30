#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivasync/tests/vshub.h"

enum { VSVIVA_SCRATCH_BYTES = 16384, VSVIVA_ARENA_BYTES = 65536, VSVIVA_HTTP_OK = 200, VSVIVA_HTTP_EMPTY = 204 };

typedef struct {
    uint8_t outcome;
    uint16_t http;
    uint16_t retry_after_s;
    uint32_t commands;
    viva_done_t done;
} vsviva_reply_t;

static const char vsviva_token_answer[] = "{\"access_token\":\"invented.token\",\"expires_in\":3600}";

static viva_session_t g_session;
static char g_scratch[VSVIVA_SCRATCH_BYTES];
static _Alignas(64) unsigned char g_arena[VSVIVA_ARENA_BYTES];
static vsviva_reply_t g_reply;

void vshub_session_reset(void) {
    memset(&g_session, 0, sizeof g_session);
}

void vshub_sale(uint32_t number, int64_t ins_utc, int32_t amount_cents) {
    vshub_sale_t *sale;
    if (vshub_viva.n_sales >= VSHUB_SALES_CAP) return;
    sale = &vshub_viva.sales[vshub_viva.n_sales++];
    sale->number = number;
    sale->ins_utc = ins_utc;
    sale->amount_cents = amount_cents;
    sale->status = CARDPAY_STATUS_FINISHED;
}

void vshub_fail(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, uint32_t times) {
    vshub_viva.fail_outcome = outcome;
    vshub_viva.fail_http = http_status;
    vshub_viva.fail_retry_after_s = retry_after_s;
    vshub_viva.fail_times = times;
}

static void command(uint16_t type, const void *payload, size_t bytes) {
    if (vshub_command(type, payload, bytes) == HUB_OK) g_reply.commands++;
}

static bool run_command(void *ctx, const ev_t *event) {
    (void)ctx;
    if (vshub_run(event) != HUB_OK) return false;
    g_reply.commands++;
    return true;
}

static void put_mark(int64_t up_to_utc) {
    cardpay_taken_up_to_t mark = {up_to_utc};
    command(CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark);
}

static void put_sale(const vshub_sale_t *row) {
    cardpay_sale_t sale;
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, row->number);
    sale.ins_utc = row->ins_utc;
    sale.night = eutime_night(row->ins_utc, CLUB_UTC_OFFSET_S);
    sale.amount_cents = row->amount_cents;
    sale.status = row->status;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    command(CARDPAY_PUT_SALE, &sale, sizeof sale);
}

static void answer_rows(int64_t from, int64_t window_end) {
    size_t index;
    for (index = 0; index < vshub_viva.n_sales; index++) {
        const vshub_sale_t *row = &vshub_viva.sales[index];
        if (row->ins_utc < from || row->ins_utc >= window_end) continue;
        put_sale(row);
        g_reply.done.rows++;
        g_reply.done.put++;
        if (row->ins_utc > g_reply.done.newest_utc) g_reply.done.newest_utc = row->ins_utc;
    }
}

static void answer_sales(const viva_arg_t *arg) {
    int64_t from = g_session.window_from_utc, window_end = g_session.window_to_utc;
    if (vshub_viva.too_large_over_s > 0 && window_end - from > vshub_viva.too_large_over_s) {
        g_reply.outcome = CLUB_NET_TOO_LARGE;
        return;
    }
    g_reply.done.from_utc = from;
    g_reply.done.to_utc = window_end;
    g_reply.done.answer = VIVA_ANSWER_DATA;
    if (arg->from_utc == 0) {
        put_mark(from);
        g_reply.done.flags |= VIVA_DONE_STARTED_FROM_CONFIG;
    }
    answer_rows(from, window_end);
    if ((arg->flags & VIVA_ARG_LAST_WINDOW) == 0 || arg->mark_utc <= 0) return;
    put_mark(arg->mark_utc);
    g_reply.done.flags |= VIVA_DONE_MARKED;
}

static void answer_wallets(const viva_arg_t *arg) {
    wallet_balance_t balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = VSHUB_WALLET;
    balance.amount_cents = 420000;
    balance.available_cents = 415000;
    balance.changed_utc = arg->now_utc;
    balance.currency = VIVA_CURRENCY_EUR;
    balance.primary = 1;
    command(WALLET_PUT_BALANCE, &balance, sizeof balance);
    g_reply.done.rows = 1;
    g_reply.done.put = 1;
    g_reply.done.answer = VIVA_ANSWER_DATA;
}

static void answer_by_parse(const club_net_wanted_t *wanted, uint16_t http, const char *body) {
    club_commands_t out = {NULL, run_command};
    uint8_t done[CLUB_NET_DONE_ARG_BYTES];
    core_arena_t arena;
    if (!core_arena_init(&arena, g_arena, sizeof g_arena)) return;
    g_reply.http = http;
    g_reply.outcome = (uint8_t)viva_parse(&g_session, wanted, http, core_str_from_cstr(body), &arena, &out, done);
    memcpy(&g_reply.done, done, sizeof g_reply.done);
}

static void answer(const club_net_wanted_t *wanted, const viva_arg_t *arg) {
    g_reply.http = VSVIVA_HTTP_OK;
    if (wanted->op == VIVA_OP_SALES) answer_sales(arg);
    if (wanted->op == VIVA_OP_WALLETS) answer_wallets(arg);
    if (wanted->op == VIVA_OP_BENEFICIARIES) g_reply.done.answer = VIVA_ANSWER_DATA;
    if (wanted->op != VIVA_OP_ACCOUNT_TXNS) return;
    if (g_session.sent == VIVA_SENT_TOKEN) {
        answer_by_parse(wanted, VSVIVA_HTTP_OK, vsviva_token_answer);
    } else {
        answer_by_parse(wanted, VSVIVA_HTTP_EMPTY, "");
    }
}

static bool scripted_failure(void) {
    if (vshub_viva.fail_times == 0) return false;
    if (vshub_viva.fail_times != VSHUB_FOREVER) vshub_viva.fail_times--;
    g_reply.outcome = vshub_viva.fail_outcome;
    g_reply.http = vshub_viva.fail_http;
    g_reply.retry_after_s = vshub_viva.fail_retry_after_s;
    if (g_reply.http == 0) return true;
    g_reply.done.answer = VIVA_ANSWER_HTTP_ERROR;
    g_reply.done.from_utc = g_session.window_from_utc;
    g_reply.done.to_utc = g_session.window_to_utc;
    return true;
}

static bool build(const club_net_wanted_t *wanted) {
    club_config_t config = {NULL, vshub_config_get};
    club_slices_t slices = vshub_slices();
    club_request_t request;
    core_buf_t scratch;
    if (!core_buf_init(&scratch, g_scratch, sizeof g_scratch)) return false;
    return viva_build(&g_session, &config, &slices, wanted, &scratch, &request);
}

static vshub_call_t *record(const club_net_wanted_t *wanted, int64_t now) {
    static vshub_call_t spare;
    vshub_call_t *call = vshub_viva.n_calls < VSHUB_CALLS_CAP ? &vshub_viva.calls[vshub_viva.n_calls++] : &spare;
    memset(call, 0, sizeof *call);
    call->operation = wanted->op;
    call->at_utc = now;
    memcpy(&call->arg, wanted->arg, sizeof call->arg);
    return call;
}

static void send_done(const club_net_wanted_t *wanted, int64_t now) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = wanted->call;
    done.op = wanted->op;
    done.adapter = CLUB_ADAPTER_VIVA;
    done.outcome = g_reply.outcome;
    done.http_status = g_reply.http;
    done.retry_after_s = g_reply.retry_after_s;
    done.commands = g_reply.commands;
    done.now_utc = now;
    memcpy(done.arg, &g_reply.done, sizeof done.arg);
    (void)vshub_command(CLUB_NET_DONE, &done, sizeof done);
}

void vshub_serve(const club_net_wanted_t *wanted, int64_t now_utc) {
    vshub_call_t *call = record(wanted, now_utc);
    memset(&g_reply, 0, sizeof g_reply);
    if (!build(wanted)) {
        g_reply.outcome = CLUB_NET_REFUSED;
    } else {
        call->exchanged = true;
        call->window_from_utc = g_session.window_from_utc;
        call->window_to_utc = g_session.window_to_utc;
        if (!scripted_failure()) answer(wanted, &call->arg);
    }
    call->outcome = g_reply.outcome;
    send_done(wanted, now_utc);
}

size_t vshub_calls_between(uint16_t operation, int64_t from_utc, int64_t to_utc) {
    size_t index, count = 0;
    for (index = 0; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *call = &vshub_viva.calls[index];
        if (operation != VIVA_OP_NONE && call->operation != operation) continue;
        if (call->at_utc >= from_utc && call->at_utc < to_utc) count++;
    }
    return count;
}

size_t vshub_calls(uint16_t operation) {
    return vshub_calls_between(operation, INT64_MIN, INT64_MAX);
}

size_t vshub_exchanges(uint16_t operation) {
    size_t index, count = 0;
    for (index = 0; index < vshub_viva.n_calls; index++) {
        const vshub_call_t *call = &vshub_viva.calls[index];
        if (call->exchanged && (operation == VIVA_OP_NONE || call->operation == operation)) count++;
    }
    return count;
}

const vshub_call_t *vshub_last_call(void) {
    return vshub_viva.n_calls == 0 ? NULL : &vshub_viva.calls[vshub_viva.n_calls - 1u];
}
