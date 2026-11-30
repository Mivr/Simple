#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/bank/banktool/tests/bkfx.h"

enum { DAY_S = 86400, CONFIDENCE = 90 };

static const char k_path[] = "Invoices/2026-11/example-invoice.pdf";
static const char k_drive_id[] = "1ExampleDriveFileIdForTestsOnly_0123";
static const char k_void_reason[] = "entered twice";
static const char k_counterparty[] = "Example Ice Ltd";

static uint8_t g_last_account[CLUB_ID_BYTES];

void bkfx_world_reset(void) {
    memset(g_last_account, 0, sizeof g_last_account);
}

cardpay_sale_t bkfx_sale_of(uint32_t seed, int64_t ins_utc, int32_t amount_cents) {
    cardpay_sale_t sale;
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, seed);
    sale.sale_id[8] = 0xA5;
    sale.ins_utc = ins_utc;
    sale.night = eutime_night(ins_utc, CLUB_UTC_OFFSET_S);
    sale.amount_cents = amount_cents;
    sale.terminal = BKFX_TERMINAL;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    return sale;
}

bool bkfx_put_sale(const cardpay_sale_t *sale) {
    return bkfx_command(CARDPAY_PUT_SALE, sale, sizeof *sale, CARDPAY_SALE_SET);
}

bool bkfx_sale(uint32_t seed, int64_t ins_utc, int32_t amount_cents) {
    cardpay_sale_t sale = bkfx_sale_of(seed, ins_utc, amount_cents);
    return bkfx_put_sale(&sale);
}

bool bkfx_viva_up_to(int64_t up_to_utc) {
    cardpay_taken_up_to_t mark = {up_to_utc};
    return bkfx_command(CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark, CARDPAY_TAKEN_UP_TO);
}

sales_receipt_t bkfx_receipt_of(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents) {
    sales_receipt_t made;
    memset(&made, 0, sizeof made);
    made.receipt = receipt;
    made.night = eutime_night(complete_utc, CLUB_UTC_OFFSET_S);
    made.complete_utc = complete_utc;
    made.card_cents = card_cents;
    made.tip_cents = tip_cents;
    made.reg = SALES_REG_BAR;
    made.status = SALES_STATUS_COMPLETE;
    made.kind = SALES_KIND_SALE;
    return made;
}

bool bkfx_put_receipt(const sales_receipt_t *receipt) {
    return bkfx_command(SALES_PUT_RECEIPT, receipt, sizeof *receipt, SALES_RECEIPT_SET);
}

bool bkfx_receipt(uint32_t receipt, int64_t complete_utc, int32_t card_cents, int32_t tip_cents) {
    sales_receipt_t made = bkfx_receipt_of(receipt, complete_utc, card_cents, tip_cents);
    return bkfx_put_receipt(&made);
}

bool bkfx_receipts_up_to(int64_t up_to_utc) {
    sales_taken_up_to_t mark = {up_to_utc};
    return bkfx_command(SALES_PUT_TAKEN_UP_TO, &mark, sizeof mark, SALES_TAKEN_UP_TO);
}

bool bkfx_put_balance(const wallet_balance_t *balance) {
    return bkfx_command(WALLET_PUT_BALANCE, balance, sizeof *balance, WALLET_BALANCE_SET);
}

bool bkfx_balance(uint64_t wallet, int64_t amount_cents, uint16_t currency, uint8_t primary, int64_t changed_utc) {
    wallet_balance_t balance;
    memset(&balance, 0, sizeof balance);
    balance.wallet = wallet;
    balance.amount_cents = amount_cents;
    balance.available_cents = amount_cents;
    balance.changed_utc = changed_utc;
    balance.currency = currency;
    balance.primary = primary;
    return bkfx_put_balance(&balance);
}

static bool put_name(const uint8_t account[CLUB_ID_BYTES], uint8_t field, const char *text) {
    wallet_name_t name;
    size_t length = strlen(text);
    memset(&name, 0, sizeof name);
    memcpy(name.account, account, CLUB_ID_BYTES);
    name.field = field;
    name.len = (uint8_t)length;
    memcpy(name.text, text, length);
    return bkfx_command(WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name, WALLET_BENEFICIARY_NAMED);
}

bool bkfx_payee(const char *account, const char *iban, const char *friendly, const char *name, bool archived) {
    wallet_beneficiary_t payee;
    memset(&payee, 0, sizeof payee);
    if (!wallet_id_from_text(core_str_from_cstr(account), payee.account)) return false;
    memcpy(payee.prev_account, g_last_account, CLUB_ID_BYTES);
    payee.iban_len = (uint8_t)strlen(iban);
    memcpy(payee.iban, iban, payee.iban_len);
    payee.flags = archived ? WALLET_BENEFICIARY_ARCHIVED : 0;
    payee.currency = 978;
    if (!bkfx_command(WALLET_PUT_BENEFICIARY, &payee, sizeof payee, WALLET_BENEFICIARY_SET)) return false;
    memcpy(g_last_account, payee.account, CLUB_ID_BYTES);
    return put_name(payee.account, WALLET_NAME_FRIENDLY, friendly) &&
           put_name(payee.account, WALLET_NAME_BENEFICIARY, name);
}

bool bkfx_payees_end(const char *last_kept) {
    wallet_beneficiary_t end;
    memset(&end, 0, sizeof end);
    if (last_kept != NULL && !wallet_id_from_text(core_str_from_cstr(last_kept), end.prev_account)) return false;
    return bkfx_submit(WALLET_PUT_BENEFICIARY, &end, sizeof end);
}

bool bkfx_txn(uint32_t seed, int64_t created_utc, int64_t amount_cents, const char *note) {
    wallet_txn_t txn;
    size_t length = strlen(note);
    memset(&txn, 0, sizeof txn);
    club_id_from_u32(txn.txn_id, seed);
    txn.created_utc = created_utc;
    txn.amount_cents = amount_cents;
    txn.balance_after_cents = 100000;
    txn.wallet = 100000000001u;
    txn.subtype = 3;
    txn.type = 2;
    txn.text_len = (uint8_t)length;
    memcpy(txn.text, note, length);
    return bkfx_command(WALLET_PUT_TXN, &txn, sizeof txn, WALLET_TXN_SET);
}

static bool send_text(uint32_t invoice, uint8_t field, const char *text) {
    core_str_t whole = core_str_from_cstr(text);
    size_t parts = textparts_count(whole), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t piece;
        if (!textparts_make(whole, part, &piece)) return false;
        club_id_from_u32(piece.owner, invoice);
        piece.field = field;
        if (!bkfx_command(INVOICES_PUT_TEXT, &piece, sizeof piece, INVOICES_TEXT_SET)) return false;
    }
    return parts > 0;
}

uint32_t bkfx_invoice_count(void) {
    const invoices_slice_t *slice = bkfx_slice(INVOICES_SLICE);
    return slice->n_records;
}

uint32_t bkfx_unread_invoice(uint32_t seed) {
    invoices_file_t file;
    uint32_t made;
    size_t position;
    memset(&file, 0, sizeof file);
    file.size = 20000u + seed;
    file.seen_utc = bkfx_now() - 3 * DAY_S;
    file.modified_utc = file.seen_utc - 3600;
    for (position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        file.checksum[position] = (uint8_t)((seed >> (8u * (position % 4u))) ^ (0x3Cu + position));
    }
    file.mime = INVOICES_MIME_PDF;
    file.path_len = (uint8_t)strlen(k_path);
    file.drive_id_len = (uint8_t)strlen(k_drive_id);
    if (!bkfx_command(INVOICES_ADD_FILE, &file, sizeof file, INVOICES_FILE_ADDED)) return 0;
    made = bkfx_invoice_count();
    if (!send_text(made, INVOICES_FIELD_PATH, k_path)) return 0;
    if (!send_text(made, INVOICES_FIELD_DRIVE_ID, k_drive_id)) return 0;
    return made;
}

static invoices_reading_t reading_of(uint32_t invoice, int32_t gross_cents, bool has_iban, uint8_t kind,
                                     uint8_t flags) {
    invoices_reading_t reading;
    int32_t today = eutime_local_day(bkfx_now(), CLUB_UTC_OFFSET_S);
    memset(&reading, 0, sizeof reading);
    reading.invoice = invoice;
    reading.issued_day = today - 10;
    reading.tax_day = today - 10;
    reading.due_day = today + 5;
    reading.vat_cents = gross_cents / 6;
    reading.net_cents = gross_cents - reading.vat_cents;
    reading.gross_cents = gross_cents;
    reading.currency = INVOICES_CURRENCY_EUR;
    reading.outcome = INVOICES_READ;
    reading.kind = kind;
    reading.method = INVOICES_METHOD_BANK;
    reading.flags = flags;
    reading.codes = has_iban ? (uint16_t)(1u << (INVOICES_FIELD_IBAN - 1u)) : 0;
    memset(reading.confidence, CONFIDENCE, sizeof reading.confidence);
    return reading;
}

uint32_t bkfx_invoice_of(uint32_t seed, int32_t gross_cents, const char *iban, uint8_t kind, uint8_t flags) {
    uint32_t made = bkfx_unread_invoice(seed);
    invoices_reading_t reading = reading_of(made, gross_cents, iban != NULL, kind, flags);
    if (made == 0 || !bkfx_command(INVOICES_PUT_READING, &reading, sizeof reading, INVOICES_READING_SET)) return 0;
    if (iban != NULL && !send_text(made, INVOICES_FIELD_IBAN, iban)) return 0;
    return made;
}

uint32_t bkfx_invoice(uint32_t seed, int32_t gross_cents, const char *iban) {
    return bkfx_invoice_of(seed, gross_cents, iban, INVOICES_KIND_INVOICE, 0);
}

bool bkfx_link(uint32_t invoice, uint8_t paid_by, uint32_t reference) {
    invoices_payment_t payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.reference = reference;
    payment.person = BKFX_BORIS;
    payment.paid_by = paid_by;
    payment.decided_utc = bkfx_now();
    return bkfx_command(INVOICES_SET_PAYMENT, &payment, sizeof payment, INVOICES_PAYMENT_SET);
}

bool bkfx_replay_elsewhere(uint32_t invoice) {
    invoices_payment_t payment;
    memset(&payment, 0, sizeof payment);
    payment.invoice = invoice;
    payment.person = BKFX_BORIS;
    payment.paid_by = INVOICES_PAID_ELSEWHERE;
    payment.decided_utc = bkfx_now();
    return bkfx_replay(INVOICES_PAYMENT_SET, &payment, sizeof payment);
}

uint32_t bkfx_cash_out(int32_t night, int32_t amount_cents) {
    const ledger_slice_t *ledger = bkfx_slice(LEDGER_SLICE);
    ledger_entry_t entry;
    memset(&entry, 0, sizeof entry);
    entry.night = night;
    entry.amount_cents = amount_cents;
    entry.recorded_by = BKFX_BORIS;
    entry.recorded_utc = bkfx_now();
    entry.direction = LEDGER_OUT;
    entry.kind = LEDGER_KIND_EXPENSE;
    entry.category = LEDGER_CATEGORY_OPERATIONS;
    memcpy(entry.counterparty, k_counterparty, strlen(k_counterparty));
    if (!bkfx_command(LEDGER_ADD_ENTRY, &entry, sizeof entry, LEDGER_ENTRY_ADDED)) return 0;
    return ledger->n_entries;
}

bool bkfx_void_cash(uint32_t entry) {
    ledger_void_t voiding;
    memset(&voiding, 0, sizeof voiding);
    voiding.entry = entry;
    voiding.voided_by = BKFX_BORIS;
    voiding.voided_utc = bkfx_now();
    voiding.reason_len = (uint8_t)strlen(k_void_reason);
    memcpy(voiding.reason, k_void_reason, voiding.reason_len);
    return bkfx_command(LEDGER_VOID_ENTRY, &voiding, sizeof voiding, LEDGER_ENTRY_VOIDED);
}

