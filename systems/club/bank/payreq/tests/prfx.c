#include "systems/club/bank/payreq/tests/prfx.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

enum { PRFX_EVENING_S = 36000, PRFX_TERMINAL = 16001, PRFX_SALE_MARK = 0xA7 };

const char prfx_iban_bg[] = "BG92PRQX40017766554433";
const char prfx_iban_de[] = "DE26700222004400556677";
const char prfx_iban_nl[] = "NL62TSTB0123987654";
const char prfx_iban_longest[] = "MT55PRQX99001234567890ABCDEFGHIJKL";

static const ev_type_t *row_in(const ev_type_t *rows, size_t count, uint16_t type_id) {
    size_t row;
    for (row = 0; row < count; row++) {
        if (rows[row].id == type_id) return &rows[row];
    }
    return NULL;
}

const ev_type_t *prfx_row(uint16_t type_id) {
    const ev_type_t *found = row_in(payreq_types, payreq_n_types, type_id);
    if (found == NULL) found = row_in(notify_types, notify_n_types, type_id);
    if (found == NULL) found = row_in(cardpay_types, cardpay_n_types, type_id);
    if (found == NULL) found = row_in(sales_types, sales_n_types, type_id);
    if (found == NULL) found = row_in(club_root_types, club_root_n_types, type_id);
    return found;
}

ev_t prfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, prfx_row(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    return event;
}

ev_t prfx_tick(int64_t now_utc) {
    club_tick_t tick = {now_utc, 4200};
    ev_t event = prfx_ev(CLUB_TICK, &tick, sizeof tick);
    event.h.mono_ms = tick.mono_ms;
    event.h.corr = 77;
    return event;
}

int32_t prfx_today(void) {
    return eutime_local_day(PRFX_NOW_UTC, CLUB_UTC_OFFSET_S);
}

bool prfx_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || (text.ptr != NULL && memcmp(text.ptr, expected, length) == 0));
}

payreq_request_t prfx_request(int32_t amount_cents, int32_t due_day, uint16_t reason_len, const char *iban) {
    payreq_request_t request;
    size_t length = strlen(iban);
    memset(&request, 0, sizeof request);
    request.requested_by = PRFX_PERSON;
    request.requested_utc = PRFX_NOW_UTC;
    request.amount_cents = amount_cents;
    request.due_day = due_day;
    request.reason_len = reason_len;
    request.iban_len = (uint8_t)length;
    memcpy(request.iban, iban, length < sizeof request.iban ? length : sizeof request.iban);
    return request;
}

payreq_paid_t prfx_paid(uint32_t request, int32_t paid_day) {
    payreq_paid_t paid;
    memset(&paid, 0, sizeof paid);
    paid.request = request;
    paid.marked_by = PRFX_PERSON + 1;
    paid.marked_utc = PRFX_NOW_UTC + 600;
    paid.paid_day = paid_day;
    paid.paid_by = PAYREQ_PAID_BY_PERSON;
    return paid;
}

payreq_cancel_t prfx_cancel(uint32_t request) {
    payreq_cancel_t cancel = {request, PRFX_PERSON + 2, PRFX_NOW_UTC + 900};
    return cancel;
}

textparts_part_t prfx_part(uint32_t request, const char *text, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    if (!textparts_make(core_str_from_cstr(text), part, &made)) memset(&made, 0xEE, sizeof made);
    club_id_from_u32(made.owner, request);
    made.field = PAYREQ_FIELD_REASON;
    return made;
}

unsigned prfx_react(const prfx_desk_t *desk, const ev_t *command, ev_t *out) {
    const void *slices[2];
    rx_emit_t emit;
    slices[0] = &desk->slice;
    slices[1] = &desk->texts;
    emit.ev = out;
    emit.n = 0;
    emit.cap = PRFX_FACTS_CAP;
    payreq_react(slices, command, &emit);
    return emit.n;
}

void prfx_fold(prfx_desk_t *desk, const ev_t *fact) {
    payreq_fold(&desk->slice, fact);
    payreq_texts_fold(&desk->texts, fact);
}

unsigned prfx_deliver(prfx_desk_t *desk, const ev_t *command, ev_t *out) {
    unsigned emitted = prfx_react(desk, command, out);
    if (emitted == 1) prfx_fold(desk, &out[0]);
    return emitted;
}

unsigned prfx_run(prfx_desk_t *desk, uint16_t type, const void *payload, size_t bytes, ev_t *out) {
    ev_t command = prfx_ev(type, payload, bytes);
    return prfx_deliver(desk, &command, out);
}

uint32_t prfx_open(prfx_desk_t *desk, int32_t amount_cents, int32_t due_day, const char *reason) {
    payreq_request_t request = prfx_request(amount_cents, due_day, (uint16_t)strlen(reason), prfx_iban_bg);
    size_t parts = textparts_count(core_str_from_cstr(reason)), part;
    uint32_t made;
    ev_t out[PRFX_FACTS_CAP];
    if (prfx_run(desk, PAYREQ_REQUEST, &request, sizeof request, out) != 1 || out[0].h.type != PAYREQ_ADDED) return 0;
    made = desk->slice.n_requests;
    for (part = 0; part < parts; part++) {
        textparts_part_t piece = prfx_part(made, reason, part);
        if (prfx_run(desk, PAYREQ_PUT_REASON, &piece, sizeof piece, out) != 1) return 0;
        if (out[0].h.type != PAYREQ_REASON_SET) return 0;
    }
    return made;
}

payreq_rejected_t prfx_rejected(const ev_t *event) {
    payreq_rejected_t rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (!ev_get(event, prfx_row(PAYREQ_REJECTED), &rejected, sizeof rejected)) rejected.reason = 0xFF;
    return rejected;
}

bool prfx_refused_with(unsigned emitted, const ev_t *out, uint8_t reason) {
    return emitted == 1 && out[0].h.type == PAYREQ_REJECTED && prfx_rejected(&out[0]).reason == reason;
}

bool prfx_added_as(unsigned emitted, const ev_t *out, uint32_t request) {
    payreq_request_t added;
    if (emitted != 1 || !ev_get(&out[0], prfx_row(PAYREQ_ADDED), &added, sizeof added)) return false;
    return added.request == request;
}

int64_t prfx_night_start(int32_t night) {
    return eutime_night_start_utc(night, CLUB_UTC_OFFSET_S);
}

int32_t prfx_tonight(int64_t now_utc) {
    return eutime_night(now_utc, CLUB_UTC_OFFSET_S);
}

void prfx_viva_sale(prfx_world_t *world, uint32_t number, int32_t night, int32_t amount_cents) {
    cardpay_sale_t sale;
    ev_t fact;
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, number);
    sale.sale_id[CLUB_ID_BYTES - 1u] = PRFX_SALE_MARK;
    sale.ins_utc = prfx_night_start(night) + PRFX_EVENING_S;
    sale.night = night;
    sale.amount_cents = amount_cents;
    sale.terminal = PRFX_TERMINAL;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    fact = prfx_ev(CARDPAY_SALE_SET, &sale, sizeof sale);
    cardpay_fold(&world->cardpay, &fact);
}

void prfx_fiscal_card(prfx_world_t *world, uint32_t receipt, int32_t night, int32_t card_cents) {
    sales_receipt_t made;
    ev_t fact;
    memset(&made, 0, sizeof made);
    made.receipt = receipt;
    made.night = night;
    made.complete_utc = prfx_night_start(night) + PRFX_EVENING_S;
    made.card_cents = card_cents;
    made.reg = SALES_REG_BAR;
    made.status = SALES_STATUS_COMPLETE;
    made.kind = SALES_KIND_SALE;
    fact = prfx_ev(SALES_RECEIPT_SET, &made, sizeof made);
    sales_fold(&world->sales, &fact);
}

void prfx_marks(prfx_world_t *world, int64_t viva_up_to_utc, int64_t fiscal_up_to_utc) {
    cardpay_taken_up_to_t viva = {viva_up_to_utc};
    sales_taken_up_to_t fiscal = {fiscal_up_to_utc};
    ev_t viva_fact = prfx_ev(CARDPAY_TAKEN_UP_TO, &viva, sizeof viva);
    ev_t fiscal_fact = prfx_ev(SALES_TAKEN_UP_TO, &fiscal, sizeof fiscal);
    cardpay_fold(&world->cardpay, &viva_fact);
    sales_fold(&world->sales, &fiscal_fact);
}

unsigned prfx_watch(const prfx_world_t *world, int64_t now_utc, ev_t *out) {
    const void *slices[4];
    ev_t tick = prfx_tick(now_utc);
    rx_emit_t emit;
    slices[0] = &world->desk.slice;
    slices[1] = &world->cardpay;
    slices[2] = &world->sales;
    slices[3] = &world->notify;
    emit.ev = out;
    emit.n = 0;
    emit.cap = PAYREQ_WATCH_MAX_EMIT;
    payreq_watch(slices, &tick, &emit);
    return emit.n;
}

static void open_notice(prfx_world_t *world, const ev_t *raise) {
    const void *slices[2];
    ev_t opened[NOTIFY_MAX_EMIT];
    rx_emit_t emit;
    slices[0] = &world->notify;
    slices[1] = &world->notes;
    emit.ev = opened;
    emit.n = 0;
    emit.cap = NOTIFY_MAX_EMIT;
    notify_react(slices, raise, &emit);
    if (emit.n == 1) notify_fold(&world->notify, &opened[0]);
}

unsigned prfx_watch_and_open(prfx_world_t *world, int64_t now_utc, notify_raise_t *raised) {
    ev_t out[PAYREQ_WATCH_MAX_EMIT];
    unsigned emitted = prfx_watch(world, now_utc, out);
    memset(raised, 0, sizeof *raised);
    if (emitted != 1) return emitted;
    if (!ev_get(&out[0], prfx_row(NOTIFY_RAISE), raised, sizeof *raised)) return 1000;
    open_notice(world, &out[0]);
    return emitted;
}
