#include "systems/club/viva/vivasync/tests/vsfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

static viva_slice_t g_sync;
static cardpay_slice_t g_cardpay;
static wallet_slice_t g_wallet;
static cal_slice_t g_cal;
static notify_slice_t g_notify;
static uint32_t g_txn_number;
static uint8_t g_event_number;
static ev_t g_emitted[VSFX_EMIT_CAP];
static size_t g_n_emitted;

static const ev_type_t *row_in(const ev_type_t *table, size_t count, uint16_t type) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (table[index].id == type) return &table[index];
    }
    return NULL;
}

static const ev_type_t *row_of(uint16_t type) {
    const ev_type_t *row = viva_type(type);
    if (row == NULL) row = row_in(club_root_types, club_root_n_types, type);
    if (row == NULL) row = row_in(cardpay_types, cardpay_n_types, type);
    if (row == NULL) row = row_in(wallet_types, wallet_n_types, type);
    if (row == NULL) row = row_in(notify_types, notify_n_types, type);
    if (row == NULL) row = row_in(cal_types, cal_n_types, type);
    return row;
}

void vsfx_reset(void) {
    memset(&g_sync, 0, sizeof g_sync);
    memset(&g_cardpay, 0, sizeof g_cardpay);
    memset(&g_wallet, 0, sizeof g_wallet);
    memset(&g_cal, 0, sizeof g_cal);
    memset(&g_notify, 0, sizeof g_notify);
    g_txn_number = 0;
    g_event_number = 0;
}

viva_slice_t *vsfx_sync(void) {
    return &g_sync;
}

const cardpay_slice_t *vsfx_cardpay(void) {
    return &g_cardpay;
}

const wallet_slice_t *vsfx_wallet(void) {
    return &g_wallet;
}

const cal_slice_t *vsfx_cal(void) {
    return &g_cal;
}

const notify_slice_t *vsfx_notify(void) {
    return &g_notify;
}

int64_t vsfx_night_start(int64_t utc) {
    return eutime_night_start_utc(eutime_night(utc, CLUB_UTC_OFFSET_S), CLUB_UTC_OFFSET_S);
}

ev_t vsfx_event(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row_of(type), payload, bytes)) event.h.type = 0;
    return event;
}

void vsfx_set_mark(int64_t up_to_utc) {
    cardpay_taken_up_to_t mark = {up_to_utc};
    ev_t event = vsfx_event(CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
    cardpay_fold(&g_cardpay, &event);
}

void vsfx_set_newest_sale(int64_t ins_utc) {
    cardpay_sale_t sale;
    ev_t event;
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, (uint32_t)(ins_utc & 0x7FFFFFFF) + 1u);
    sale.ins_utc = ins_utc;
    sale.night = eutime_night(ins_utc, CLUB_UTC_OFFSET_S);
    sale.amount_cents = 1250;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    event = vsfx_event(CARDPAY_SALE_SET, &sale, sizeof sale);
    cardpay_fold(&g_cardpay, &event);
}

void vsfx_set_primary_wallet(uint64_t wallet) {
    wallet_balance_t balance;
    ev_t event;
    memset(&balance, 0, sizeof balance);
    balance.wallet = wallet;
    balance.amount_cents = 420000;
    balance.available_cents = 410000;
    balance.changed_utc = VSFX_WINTER_NOON;
    balance.currency = VIVA_CURRENCY_EUR;
    balance.primary = 1;
    event = vsfx_event(WALLET_BALANCE_SET, &balance, sizeof balance);
    wallet_fold(&g_wallet, &event);
}

void vsfx_set_newest_txn(int64_t created_utc) {
    wallet_txn_t txn;
    ev_t event;
    memset(&txn, 0, sizeof txn);
    club_id_from_u32(txn.txn_id, ++g_txn_number);
    txn.created_utc = created_utc;
    txn.amount_cents = -1500;
    txn.wallet = VSFX_WALLET;
    txn.type = 1;
    event = vsfx_event(WALLET_TXN_SET, &txn, sizeof txn);
    wallet_fold(&g_wallet, &event);
}

void vsfx_set_event(int64_t start_utc, int64_t end_utc, uint8_t status) {
    cal_event_core_t core;
    ev_t event;
    memset(&core, 0, sizeof core);
    core.id[0] = 0x45;
    core.id[CLUB_ID_BYTES - 1] = ++g_event_number;
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = 1;
    core.status = status;
    event = vsfx_event(CAL_EVENT_SET, &core, sizeof core);
    cal_fold(&g_cal, &event);
}

void vsfx_open_notification(uint16_t kind, const uint8_t subject[CLUB_ID_BYTES]) {
    notify_opened_t opened;
    ev_t event;
    memset(&opened, 0, sizeof opened);
    opened.raised_utc = VSFX_WINTER_NOON;
    memcpy(opened.subject, subject, CLUB_ID_BYTES);
    memcpy(opened.title, "Invented title", 14);
    opened.kind = kind;
    event = vsfx_event(NOTIFY_OPENED, &opened, sizeof opened);
    notify_fold(&g_notify, &event);
}

void vsfx_fold_event(uint16_t type, const void *payload, size_t bytes) {
    ev_t event = vsfx_event(type, payload, bytes);
    viva_fold(&g_sync, &event);
}

void vsfx_fold_started(uint32_t call, uint16_t operation, const viva_arg_t *arg) {
    viva_started_t started;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.op = operation;
    started.arg = *arg;
    vsfx_fold_event(VIVA_STARTED, &started, sizeof started);
}

void vsfx_fold_requested(void) {
    viva_sync_requested_t requested;
    memset(&requested, 0, sizeof requested);
    vsfx_fold_event(VIVA_SYNC_REQUESTED, &requested, sizeof requested);
}

viva_ended_t vsfx_ended(uint8_t outcome, int64_t now_utc) {
    viva_ended_t ended;
    memset(&ended, 0, sizeof ended);
    ended.call = g_sync.call;
    ended.op = g_sync.op;
    ended.outcome = outcome;
    ended.http_status = outcome == CLUB_NET_OK ? 200 : 0;
    ended.now_utc = now_utc;
    ended.done.answer = outcome == CLUB_NET_OK ? VIVA_ANSWER_DATA : VIVA_ANSWER_NONE;
    ended.done.from_utc = g_sync.arg.from_utc;
    ended.done.to_utc = g_sync.arg.to_utc;
    return ended;
}

void vsfx_fold_ended(const viva_ended_t *ended) {
    vsfx_fold_event(VIVA_ENDED, ended, sizeof *ended);
}

bool vsfx_pick(int64_t now_utc, viva_started_t *out) {
    return viva_pick(&g_sync, &g_cardpay, &g_wallet, &g_cal, now_utc, out);
}

bool vsfx_begin(int64_t now_utc, viva_started_t *out) {
    if (!vsfx_pick(now_utc, out)) return false;
    vsfx_fold_started(out->call, out->op, &out->arg);
    return true;
}

void vsfx_finish(uint8_t outcome, int64_t now_utc) {
    viva_ended_t ended = vsfx_ended(outcome, now_utc);
    vsfx_fold_ended(&ended);
}

void vsfx_finish_rows(int64_t now_utc, uint32_t rows) {
    viva_ended_t ended = vsfx_ended(CLUB_NET_OK, now_utc);
    ended.done.rows = rows;
    vsfx_fold_ended(&ended);
}

void vsfx_finish_limited(int64_t now_utc, uint16_t retry_after_s) {
    viva_ended_t ended = vsfx_ended(CLUB_NET_LIMITED, now_utc);
    ended.http_status = 429;
    ended.retry_after_s = retry_after_s;
    vsfx_fold_ended(&ended);
}

static size_t react(rx_react_fn reactor, const void *const *slices, const ev_t *input) {
    rx_emit_t emit = {g_emitted, 0, VSFX_EMIT_CAP};
    memset(g_emitted, 0, sizeof g_emitted);
    reactor(slices, input, &emit);
    g_n_emitted = emit.n;
    return g_n_emitted;
}

size_t vsfx_tick(int64_t now_utc) {
    const void *slices[] = {&g_sync, &g_cardpay, &g_wallet, &g_cal};
    club_tick_t tick = {now_utc, 0};
    ev_t input = vsfx_event(CLUB_TICK, &tick, sizeof tick);
    return react(viva_react_tick, slices, &input);
}

size_t vsfx_sync_now(uint8_t adapter) {
    const void *slices[] = {&g_sync, &g_cardpay, &g_wallet, &g_cal};
    club_sync_now_t now;
    ev_t input;
    memset(&now, 0, sizeof now);
    now.adapter = adapter;
    input = vsfx_event(CLUB_SYNC_NOW, &now, sizeof now);
    return react(viva_react_tick, slices, &input);
}

club_net_done_t vsfx_net_done(uint8_t outcome, uint16_t http_status, int64_t now_utc) {
    club_net_done_t done;
    memset(&done, 0, sizeof done);
    done.call = g_sync.call;
    done.op = g_sync.op;
    done.adapter = CLUB_ADAPTER_VIVA;
    done.outcome = outcome;
    done.http_status = http_status;
    done.now_utc = now_utc;
    return done;
}

size_t vsfx_done(const club_net_done_t *done) {
    const void *slices[] = {&g_sync, &g_notify};
    ev_t input = vsfx_event(CLUB_NET_DONE, done, sizeof *done);
    return react(viva_react_done, slices, &input);
}

uint16_t vsfx_type_at(size_t index) {
    return index < g_n_emitted ? g_emitted[index].h.type : 0;
}

bool vsfx_payload(size_t index, uint16_t type, void *payload, size_t bytes) {
    if (index >= g_n_emitted || g_emitted[index].h.type != type) return false;
    return ev_get(&g_emitted[index], row_of(type), payload, bytes);
}
