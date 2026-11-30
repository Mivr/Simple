#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum { PAYEE_ACCOUNT, PAYEE_IBAN, PAYEE_NAME, PAYEE_FRIENDLY, PAYEE_CURRENCY, PAYEE_ARCHIVED, PAYEE_KEYS };

typedef struct {
    uint8_t account[CLUB_ID_BYTES];
    char iban[WALLET_IBAN_MAX];
    uint8_t iban_len;
    uint8_t flags;
    uint16_t currency;
    uint8_t name_len;
    uint8_t name_flags;
    uint8_t friendly_len;
    uint8_t friendly_flags;
    char name[WALLET_NAME_MAX];
    char friendly[WALLET_NAME_MAX];
} viva_payee_t;

typedef struct {
    viva_payee_t payee;
    bool account_ok;
    bool iban_ok;
    bool bad;
} viva_payee_row_t;

typedef struct {
    viva_payee_row_t row;
    viva_payee_t list[WALLET_BENEFICIARIES_CAP];
    uint32_t count;
} viva_payees_t;

static const char *const payee_keys[PAYEE_KEYS] = {"BankAccountId", "Iban",         "BeneficiaryName",
                                                   "FriendlyName",  "CurrencyCode", "IsArchived"};

static bool take_account(const viva_reader_t *reader, jpull_kind_t kind, uint8_t account[CLUB_ID_BYTES]) {
    if ((kind != JP_STRING && kind != JP_NUMBER) || reader->tok.overlong) return false;
    return viva_account_id(reader->tok.text, account);
}

static bool take_name(const viva_reader_t *reader, jpull_kind_t kind, char *out, uint8_t *len, uint8_t *flags) {
    core_str_t text;
    bool cut = false;
    if (kind == JP_NULL) return true;
    if (!viva_value_string(reader, kind, &text)) return false;
    *len = (uint8_t)viva_clean_copy(text, out, WALLET_NAME_MAX, &cut);
    *flags = cut ? WALLET_NAME_FLAG_CUT : 0;
    return true;
}

static bool take_flag(viva_payee_t *payee, jpull_kind_t kind) {
    if (kind == JP_TRUE) payee->flags = WALLET_BENEFICIARY_ARCHIVED;
    return kind == JP_TRUE || kind == JP_FALSE || kind == JP_NULL;
}

static bool take_currency(const viva_reader_t *reader, jpull_kind_t kind, uint16_t *currency) {
    return kind == JP_NULL || viva_value_currency(reader, kind, currency);
}

static viva_take_t payee_field(viva_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind) {
    viva_payee_row_t *entry = row;
    viva_payee_t *payee = &entry->payee;
    const viva_reader_t *reader = &walk->reader;
    core_str_t text;
    bool fine = true;
    if (key == PAYEE_ACCOUNT) entry->account_ok = take_account(reader, kind, payee->account);
    if (key == PAYEE_IBAN) {
        entry->iban_ok = viva_value_string(reader, kind, &text) && viva_iban_clean(text, payee->iban, &payee->iban_len);
    }
    if (key == PAYEE_NAME) fine = take_name(reader, kind, payee->name, &payee->name_len, &payee->name_flags);
    if (key == PAYEE_FRIENDLY) {
        fine = take_name(reader, kind, payee->friendly, &payee->friendly_len, &payee->friendly_flags);
    }
    if (key == PAYEE_CURRENCY) fine = take_currency(reader, kind, &payee->currency);
    if (key == PAYEE_ARCHIVED) fine = take_flag(payee, kind);
    if (!fine) entry->bad = true;
    return VIVA_TAKE_SKIP;
}

static bool insert_sorted(viva_payees_t *payees, const viva_payee_t *payee) {
    uint32_t position = 0;
    int order = 1;
    while (position < payees->count) {
        order = memcmp(payees->list[position].account, payee->account, CLUB_ID_BYTES);
        if (order >= 0) break;
        position++;
    }
    if (position < payees->count && order == 0) return false;
    if (payees->count == WALLET_BENEFICIARIES_CAP) return false;
    memmove(&payees->list[position + 1], &payees->list[position], (payees->count - position) * sizeof *payee);
    payees->list[position] = *payee;
    payees->count++;
    return true;
}

static void payee_end(viva_walk_t *walk, void *row, bool repeated) {
    viva_payee_row_t *entry = row;
    viva_payees_t *payees = (viva_payees_t *)row;
    if (repeated || entry->bad || !entry->account_ok || !entry->iban_ok || !insert_sorted(payees, &entry->payee)) {
        viva_count_skip(walk);
    }
}

static const viva_rows_t payee_rows = {payee_keys, PAYEE_KEYS, payee_field, payee_end, sizeof(viva_payee_row_t)};

static bool issue_name(viva_walk_t *walk, const uint8_t *account, uint8_t field, const char *text, uint8_t len,
                       uint8_t flags) {
    wallet_name_t name;
    memset(&name, 0, sizeof name);
    memcpy(name.account, account, CLUB_ID_BYTES);
    name.field = field;
    name.flags = flags;
    name.len = len;
    memcpy(name.text, text, len);
    return viva_issue(walk, WALLET_PUT_BENEFICIARY_NAME, &name, sizeof name);
}

static bool issue_payee(viva_walk_t *walk, const viva_payee_t *payee, const uint8_t *prev) {
    wallet_beneficiary_t put;
    memset(&put, 0, sizeof put);
    memcpy(put.account, payee->account, CLUB_ID_BYTES);
    memcpy(put.prev_account, prev, CLUB_ID_BYTES);
    memcpy(put.iban, payee->iban, payee->iban_len);
    put.iban_len = payee->iban_len;
    put.flags = payee->flags;
    put.currency = payee->currency;
    if (!viva_issue(walk, WALLET_PUT_BENEFICIARY, &put, sizeof put)) return false;
    if (!issue_name(walk, payee->account, WALLET_NAME_BENEFICIARY, payee->name, payee->name_len, payee->name_flags)) {
        return false;
    }
    if (!issue_name(walk, payee->account, WALLET_NAME_FRIENDLY, payee->friendly, payee->friendly_len,
                    payee->friendly_flags)) {
        return false;
    }
    walk->done.put += 3;
    return true;
}

static bool issue_end(viva_walk_t *walk, const uint8_t *prev) {
    wallet_beneficiary_t end;
    memset(&end, 0, sizeof end);
    memcpy(end.prev_account, prev, CLUB_ID_BYTES);
    if (!viva_issue(walk, WALLET_PUT_BENEFICIARY, &end, sizeof end)) return false;
    walk->done.flags |= VIVA_DONE_LIST_COMPLETE;
    return true;
}

static const uint8_t *previous_of(const viva_payees_t *payees, uint32_t index, bool complete) {
    static const uint8_t none[CLUB_ID_BYTES] = {0};
    if (!complete) return payees->list[index].account;
    return index == 0 ? none : payees->list[index - 1u].account;
}

bool viva_parse_payees(viva_walk_t *walk) {
    viva_payees_t *payees = viva_walk_alloc(walk, sizeof *payees);
    bool complete;
    uint32_t index;
    if (payees == NULL || viva_reader_next(&walk->reader) != JP_BEGIN_ARR) return false;
    if (!viva_walk_array(walk, payees, &payee_rows)) return false;
    complete = walk->done.skipped == 0;
    for (index = 0; index < payees->count; index++) {
        if (!issue_payee(walk, &payees->list[index], previous_of(payees, index, complete))) return false;
    }
    return !complete || issue_end(walk, previous_of(payees, payees->count, complete));
}
