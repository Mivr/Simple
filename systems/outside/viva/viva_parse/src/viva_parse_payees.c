#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_glue.h"

enum { PAYEE_ACCOUNT, PAYEE_IBAN, PAYEE_NAME, PAYEE_FRIENDLY, PAYEE_CURRENCY, PAYEE_ARCHIVED, PAYEE_KEYS };

enum { PUTS_PER_PAYEE = 3 };

static const char *const payee_keys[PAYEE_KEYS] = {"BankAccountId", "Iban",         "BeneficiaryName",
                                                   "FriendlyName",  "CurrencyCode", "IsArchived"};

static const uint8_t no_account[VIVA_PARSE_ID_BYTES];

static bool take_account(const viva_parse_reader *reader, jpull_kind_t kind, uint8_t account[VIVA_PARSE_ID_BYTES]) {
    if ((kind != JP_STRING && kind != JP_NUMBER) || reader->tok.overlong) return false;
    return viva_parse_account_id(reader->tok.text, account);
}

static bool take_name(const viva_parse_reader *reader, jpull_kind_t kind, viva_parse_payee *payee, bool friendly) {
    core_str_t text;
    bool cut = false;
    uint8_t length;
    if (kind == JP_NULL) return true;
    if (!viva_parse_value_string(reader, kind, &text)) return false;
    length = (uint8_t)viva_parse_clean_copy(text, friendly ? payee->friendly : payee->name, BANK_NAME_MAX, &cut);
    if (friendly) {
        payee->friendly_len = length;
        payee->friendly_flags = cut ? BANK_NAME_CUT : 0;
    } else {
        payee->name_len = length;
        payee->name_flags = cut ? BANK_NAME_CUT : 0;
    }
    return true;
}

static bool take_flag(viva_parse_payee *payee, jpull_kind_t kind) {
    if (kind == JP_TRUE) payee->flags = BANK_BENEFICIARY_ARCHIVED;
    return kind == JP_TRUE || kind == JP_FALSE || kind == JP_NULL;
}

static bool take_currency(const viva_parse_reader *reader, jpull_kind_t kind, uint16_t *currency) {
    return kind == JP_NULL || viva_parse_value_currency(reader, kind, currency);
}

static bool take_names(const viva_parse_reader *reader, viva_parse_payee *payee, uint8_t key, jpull_kind_t kind) {
    if (key == PAYEE_NAME) return take_name(reader, kind, payee, false);
    if (key == PAYEE_FRIENDLY) return take_name(reader, kind, payee, true);
    if (key == PAYEE_CURRENCY) return take_currency(reader, kind, &payee->currency);
    if (key == PAYEE_ARCHIVED) return take_flag(payee, kind);
    return true;
}

static void payee_start(viva_parse_walker *walker) {
    memset(&walker->payee, 0, sizeof walker->payee);
}

static int payee_field(viva_parse_walker *walker, uint8_t key, jpull_kind_t kind) {
    viva_parse_payee_row *row = &walker->payee;
    const viva_parse_reader *reader = &walker->reader;
    core_str_t text;
    if (key == PAYEE_ACCOUNT) row->account_ok = take_account(reader, kind, row->payee.account);
    if (key == PAYEE_IBAN) {
        row->iban_ok = viva_parse_value_string(reader, kind, &text) &&
                       viva_parse_iban_clean(text, row->payee.iban, &row->payee.iban_len);
    }
    if (!take_names(reader, &row->payee, key, kind)) row->bad = true;
    return VIVA_PARSE_TAKE_SKIP;
}

static bool insert_sorted(viva_parse_payees *payees, const viva_parse_payee *payee) {
    uint32_t position = 0;
    int order = 1;
    while (position < payees->count) {
        order = memcmp(payees->list[position].account, payee->account, VIVA_PARSE_ID_BYTES);
        if (order >= 0) break;
        position++;
    }
    if (position < payees->count && order == 0) return false;
    if (payees->count >= VIVA_PARSE_PAYEES_MAX) return false;
    memmove(&payees->list[position + 1], &payees->list[position], (payees->count - position) * sizeof *payee);
    payees->list[position] = *payee;
    payees->count++;
    return true;
}

static void payee_end(viva_parse_walker *walker, bool repeated) {
    viva_parse_payee_row *row = &walker->payee;
    if (repeated || row->bad || !row->account_ok || !row->iban_ok || !insert_sorted(&walker->payees, &row->payee)) {
        viva_parse_count_skip(walker);
    }
}

static const viva_parse_rows payee_rows = {payee_keys, PAYEE_KEYS, payee_start, payee_field, payee_end};

static bool put_name(viva_parse_walker *walker, const uint8_t *account, uint8_t field, const viva_parse_payee *payee) {
    bank_wallet_name name;
    bool beneficiary = field == BANK_NAME_BENEFICIARY;
    memset(&name, 0, sizeof name);
    memcpy(name.account, account, VIVA_PARSE_ID_BYTES);
    name.field = field;
    name.flags = beneficiary ? payee->name_flags : payee->friendly_flags;
    name.len = beneficiary ? payee->name_len : payee->friendly_len;
    memcpy(name.text, beneficiary ? payee->name : payee->friendly, sizeof name.text);
    return viva_parse_emitted(walker, !walker->failed && viva_parse_emit_bank_wallet_put_beneficiary_name(walker->out, &name));
}

static bool put_payee(viva_parse_walker *walker, const viva_parse_payee *payee, const uint8_t *prev) {
    bank_wallet_beneficiary put;
    memset(&put, 0, sizeof put);
    memcpy(put.account, payee->account, VIVA_PARSE_ID_BYTES);
    memcpy(put.prev_account, prev, VIVA_PARSE_ID_BYTES);
    memcpy(put.iban, payee->iban, sizeof put.iban);
    put.iban_len = payee->iban_len;
    put.flags = payee->flags;
    put.currency = payee->currency;
    if (!viva_parse_emitted(walker, !walker->failed && viva_parse_emit_bank_wallet_put_beneficiary(walker->out, &put))) {
        return false;
    }
    if (!put_name(walker, payee->account, BANK_NAME_BENEFICIARY, payee)) return false;
    if (!put_name(walker, payee->account, BANK_NAME_FRIENDLY, payee)) return false;
    viva_parse_count_put(walker, PUTS_PER_PAYEE);
    return true;
}

static bool put_end(viva_parse_walker *walker, const uint8_t *prev) {
    bank_wallet_beneficiary end;
    memset(&end, 0, sizeof end);
    memcpy(end.prev_account, prev, VIVA_PARSE_ID_BYTES);
    if (!viva_parse_emitted(walker, !walker->failed && viva_parse_emit_bank_wallet_put_beneficiary(walker->out, &end))) {
        return false;
    }
    walker->done.flags |= VIVA_DONE_LIST_COMPLETE;
    return true;
}

static const uint8_t *previous_of(const viva_parse_payees *payees, uint32_t place, bool complete) {
    if (!complete) return payees->list[place].account;
    return place == 0 ? no_account : payees->list[place - 1u].account;
}

static int scan(viva_parse_walker *walker) {
    walker->payees.count = 0;
    walker->done.rows = 0;
    walker->done.skipped = 0;
    walker->limit = UINT32_MAX;
    return viva_parse_rows_read(walker, &payee_rows);
}

static int put_from(viva_parse_walker *walker, uint32_t first, bool complete) {
    const viva_parse_payees *payees = &walker->payees;
    uint32_t last = payees->count - first > VIVA_PARSE_PAYEES_SLICE ? first + VIVA_PARSE_PAYEES_SLICE : payees->count;
    for (uint32_t place = first; place < last; place++) {
        if (!put_payee(walker, &payees->list[place], previous_of(payees, place, complete))) return VIVA_PARSE_FAILED;
    }
    walker->pause_offset = last;
    if (last < payees->count) return VIVA_PARSE_PAUSED;
    if (complete && !put_end(walker, previous_of(payees, last, complete))) return VIVA_PARSE_FAILED;
    return VIVA_PARSE_ENDED;
}

int viva_parse_payees_slice(viva_parse_walker *walker, const viva_parse_job *job) {
    int read = scan(walker);
    if (read != VIVA_PARSE_ENDED) return read;
    if (job->first_row > walker->payees.count) return VIVA_PARSE_BROKEN;
    if (job->inline_body && walker->payees.count > VIVA_PARSE_PAYEES_SLICE) return VIVA_PARSE_BROKEN;
    return put_from(walker, job->first_row, walker->done.skipped == 0);
}
