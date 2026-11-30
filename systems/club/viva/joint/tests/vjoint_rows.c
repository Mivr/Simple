#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum { MONEY_ROOM = 32, TIME_ROOM = 40, CURRENCY_ROOM = 8, SUMMER_OFFSET_S = 10800 };

static void key(json_writer_t *writer, const char *name) { json_w_key(writer, core_str_from_cstr(name)); }

static void text_member(json_writer_t *writer, const char *name, const char *value) {
    key(writer, name);
    json_w_string(writer, core_str_from_cstr(value));
}

static void money_member(json_writer_t *writer, const char *name, int64_t cents) {
    char text[MONEY_ROOM];
    vj_money_text(cents, text, sizeof text);
    key(writer, name);
    json_w_number_text(writer, core_str_from_cstr(text));
}

static void time_member(json_writer_t *writer, const char *name, int64_t utc) {
    char text[TIME_ROOM];
    size_t len = vj_local_text(utc, text);
    const char *zone = eutime_offset_s(utc, CLUB_UTC_OFFSET_S) == SUMMER_OFFSET_S ? ".250+03:00" : ".250+02:00";
    memcpy(text + len, zone, strlen(zone) + 1u);
    text_member(writer, name, text);
}

static void uuid_member(json_writer_t *writer, const char *name, uint32_t number) {
    char text[VJ_UUID_TEXT + 1];
    if (number == 0) {
        key(writer, name);
        json_w_null(writer);
        return;
    }
    (void)vj_uuid_text(number, text);
    text_member(writer, name, text);
}

static void currency_member(json_writer_t *writer, uint16_t currency) {
    char text[CURRENCY_ROOM];
    core_buf_t digits;
    if (currency == 0) {
        key(writer, "CurrencyCode");
        json_w_null(writer);
        return;
    }
    (void)core_buf_init(&digits, text, sizeof text - 1u);
    core_buf_put_u64(&digits, currency);
    text[core_buf_overflow(&digits) ? 0 : core_buf_len(&digits)] = '\0';
    text_member(writer, "CurrencyCode", text);
}

static void sale_kind(json_writer_t *writer, const vj_sale_t *sale) {
    char status[2] = {sale->status, '\0'};
    text_member(writer, "StatusId", status);
    key(writer, "TransactionType");
    json_w_begin_object(writer);
    key(writer, "TransactionTypeId");
    json_w_u64(writer, sale->type);
    text_member(writer, "Name", sale->type == CARDPAY_TYPE_CHARGE ? "CardCharge" : "CardRefund");
    json_w_end_object(writer);
}

static void sale_money(json_writer_t *writer, const vj_sale_t *sale) {
    money_member(writer, "Amount", sale->amount_cents);
    if (sale->tip_cents == 0) {
        key(writer, "TipAmount");
        json_w_null(writer);
    } else {
        money_member(writer, "TipAmount", sale->tip_cents);
    }
    money_member(writer, "Commission", sale->commission_cents);
    currency_member(writer, sale->currency);
}

static void write_sale(json_writer_t *writer, const vj_sale_t *sale) {
    json_w_begin_object(writer);
    text_member(writer, "MerchantTrns", "invented-order");
    uuid_member(writer, "TransactionId", sale->number);
    time_member(writer, "InsDate", sale->ins_utc);
    sale_kind(writer, sale);
    sale_money(writer, sale);
    key(writer, "SourceTerminalId");
    json_w_u64(writer, sale->terminal);
    uuid_member(writer, "ParentId", sale->parent);
    json_w_end_object(writer);
}

static bool finish(json_writer_t *writer, core_buf_t *out) { return json_w_done(writer) && !core_buf_overflow(out); }

bool vj_write_sales(core_buf_t *out, int64_t from_utc, int64_t to_utc, int64_t now_utc) {
    json_writer_t writer;
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_object(&writer);
    key(&writer, "Transactions");
    json_w_begin_array(&writer);
    for (size_t index = 0; index < vj_viva.n_sales; index++) {
        const vj_sale_t *sale = &vj_viva.sales[index];
        if (sale->ins_utc >= from_utc && sale->ins_utc <= to_utc && sale->ins_utc <= now_utc) {
            write_sale(&writer, sale);
        }
    }
    json_w_end_array(&writer);
    key(&writer, "ErrorCode");
    json_w_u64(&writer, 0);
    key(&writer, "ErrorText");
    json_w_null(&writer);
    key(&writer, "Success");
    json_w_bool(&writer, true);
    json_w_end_object(&writer);
    return finish(&writer, out);
}

static void write_wallet(json_writer_t *writer, const vj_wallet_t *wallet) {
    json_w_begin_object(writer);
    key(writer, "Iban");
    json_w_null(writer);
    key(writer, "WalletId");
    json_w_u64(writer, wallet->wallet);
    key(writer, "IsPrimary");
    json_w_bool(writer, wallet->primary);
    money_member(writer, "Amount", wallet->amount_cents);
    money_member(writer, "Available", wallet->available_cents);
    key(writer, "Overdraft");
    json_w_null(writer);
    text_member(writer, "FriendlyName", wallet->primary ? "Invented main" : "Invented spare");
    currency_member(writer, VIVA_CURRENCY_EUR);
    json_w_end_object(writer);
}

bool vj_write_wallets(core_buf_t *out) {
    json_writer_t writer;
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_array(&writer);
    for (size_t index = 0; index < vj_viva.n_wallets; index++) write_wallet(&writer, &vj_viva.wallets[index]);
    json_w_end_array(&writer);
    return finish(&writer, out);
}

static void write_payee(json_writer_t *writer, const vj_payee_t *payee) {
    json_w_begin_object(writer);
    uuid_member(writer, "BankAccountId", payee->number);
    text_member(writer, "Iban", payee->iban);
    text_member(writer, "BeneficiaryName", payee->name);
    if (payee->friendly[0] == '\0') {
        key(writer, "FriendlyName");
        json_w_null(writer);
    } else {
        text_member(writer, "FriendlyName", payee->friendly);
    }
    currency_member(writer, payee->currency);
    key(writer, "IsArchived");
    json_w_bool(writer, payee->archived);
    json_w_end_object(writer);
}

bool vj_write_payees(core_buf_t *out) {
    json_writer_t writer;
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_array(&writer);
    for (size_t index = vj_viva.n_payees; index > 0; index--) {
        if (!vj_viva.payees[index - 1u].removed) write_payee(&writer, &vj_viva.payees[index - 1u]);
    }
    json_w_end_array(&writer);
    return finish(&writer, out);
}

bool vj_write_refusal(core_buf_t *out) {
    json_writer_t writer;
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_object(&writer);
    key(&writer, "ErrorCode");
    json_w_u64(&writer, VJ_REFUSAL_CODE);
    text_member(&writer, "ErrorText", "invented refusal");
    key(&writer, "Success");
    json_w_bool(&writer, false);
    key(&writer, "EventId");
    json_w_u64(&writer, 0);
    json_w_end_object(&writer);
    return finish(&writer, out);
}
