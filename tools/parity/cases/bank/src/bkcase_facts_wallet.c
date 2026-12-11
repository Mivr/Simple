#include <stdio.h>
#include <string.h>

#include "systems/club/bank/wallet/wallet.h"
#include "tools/parity/cases/bank/bkcase_facts.h"

enum { ROOM = 64, CURRENCY_EUR = 978, CURRENCY_BGN = 975, SUBTYPE = 3, TYPE = 2, AFTER_CENTS = 100000 };

static bool balance(bkcase_target *target, const wallet_balance_t *value) {
    bkcase_target_group(target);
    return bkcase_target_put(target, WALLET_BALANCE_SET, value, sizeof *value);
}

static bool put_name(bkcase_target *target, const uint8_t account[CLUB_ID_BYTES], uint8_t field, const char *text) {
    wallet_name_t name;
    size_t length = strlen(text);
    memset(&name, 0, sizeof name);
    memcpy(name.account, account, CLUB_ID_BYTES);
    name.field = field;
    name.len = (uint8_t)length;
    memcpy(name.text, text, length);
    bkcase_target_group(target);
    return bkcase_target_put(target, WALLET_BENEFICIARY_NAMED, &name, sizeof name);
}

typedef struct payee_row {
    const char *account;
    const char *iban;
    const char *friendly;
    const char *name;
    uint8_t flags;
} payee_row;

static bool payee(bkcase_target *target, const payee_row *row) {
    wallet_beneficiary_t made;
    memset(&made, 0, sizeof made);
    if (!wallet_id_from_text(core_str_from_cstr(row->account), made.account)) {
        return false;
    }
    made.iban_len = (uint8_t)strlen(row->iban);
    memcpy(made.iban, row->iban, made.iban_len);
    made.flags = row->flags;
    made.currency = CURRENCY_EUR;
    bkcase_target_group(target);
    if (!bkcase_target_put(target, WALLET_BENEFICIARY_SET, &made, sizeof made)) {
        return false;
    }
    return put_name(target, made.account, WALLET_NAME_FRIENDLY, row->friendly) &&
           put_name(target, made.account, WALLET_NAME_BENEFICIARY, row->name);
}

static bool gone(bkcase_target *target, const payee_row *row) {
    payee_row marked = *row;
    wallet_beneficiary_t made;
    memset(&made, 0, sizeof made);
    if (!wallet_id_from_text(core_str_from_cstr(marked.account), made.account)) {
        return false;
    }
    made.iban_len = (uint8_t)strlen(marked.iban);
    memcpy(made.iban, marked.iban, made.iban_len);
    made.flags = (uint8_t)(marked.flags | WALLET_BENEFICIARY_GONE);
    made.currency = CURRENCY_EUR;
    bkcase_target_group(target);
    return bkcase_target_put(target, WALLET_BENEFICIARY_SET, &made, sizeof made);
}

typedef struct txn_row {
    uint32_t seed;
    int64_t utc;
    int64_t cents;
    const char *note;
} txn_row;

static bool txn(bkcase_target *target, const txn_row *row) {
    wallet_txn_t made;
    size_t length = strlen(row->note);
    memset(&made, 0, sizeof made);
    club_id_from_u32(made.txn_id, row->seed);
    made.created_utc = row->utc;
    made.amount_cents = row->cents;
    made.balance_after_cents = AFTER_CENTS;
    made.wallet = 100000000001u;
    made.subtype = SUBTYPE;
    made.type = TYPE;
    made.text_len = (uint8_t)length;
    memcpy(made.text, row->note, length);
    bkcase_target_group(target);
    return bkcase_target_put(target, WALLET_TXN_SET, &made, sizeof made);
}

static bool balances(bkcase_target *target) {
    wallet_balance_t first;
    wallet_balance_t second;
    memset(&first, 0, sizeof first);
    memset(&second, 0, sizeof second);
    first.wallet = 100000000001u;
    first.amount_cents = -1250;
    first.available_cents = 48750;
    first.overdraft_cents = 50000;
    first.changed_utc = bkcase_local("2026-11-30", 14, 5);
    first.currency = CURRENCY_EUR;
    first.primary = 1;
    second.wallet = 100000000002u;
    second.changed_utc = first.changed_utc;
    second.currency = CURRENCY_BGN;
    return balance(target, &first) && balance(target, &second);
}

static const payee_row story_payees[] = {
    {"3b1f0c2e-8a47-4d55-b0c1-2e3f4a5b6c7d", "BG95EXMP12341012345678", "Ice supplier", "Example Ice Ltd", 0},
    {"9d2e4f60-1a2b-4c3d-8e9f-0a1b2c3d4e5f", "BG73TEST56781098765432", "Sound rental", "Example Audio Ltd", WALLET_BENEFICIARY_ARCHIVED},
    {"e5b18c32-6f70-4b2c-8d3e-4f5a6b7c8d9e", "BG50TEST00012345678901", "Example Lights Ltd", "Example Lights Ltd", 0},
    {"c4a07b21-5e6f-4a1b-9c2d-3e4f5a6b7c8d", "BG15XMPL98765432109876", "Bar stools", "Example Seating Ltd", 0},
};

bool bkcase_facts_wallet(bkcase_target *target) {
    bool done;
    done = balances(target);
    for (size_t index = 0; done && index < sizeof story_payees / sizeof story_payees[0]; index++) {
        done = payee(target, &story_payees[index]);
    }
    done = done && gone(target, &story_payees[3]);
    done = done && txn(target, &(txn_row){1, bkcase_local("2026-11-20", 9, 0), 250000, "Payout"});
    done = done && txn(target, &(txn_row){2, bkcase_local("2026-11-25", 23, 30), -1250, ""});
    return done && txn(target, &(txn_row){3, bkcase_local("2026-11-29", 10, 0), -1250, "Card fees"});
}

bool bkcase_facts_payees(bkcase_target *target, uint32_t count) {
    char account[ROOM];
    char friendly[ROOM + ROOM];
    char name[ROOM + ROOM];
    for (uint32_t position = 0; position < count; position++) {
        (void)snprintf(account, sizeof account, "%08x-0000-4000-8000-000000000000", position + 1u);
        (void)snprintf(friendly, sizeof friendly, "Friendly name %03u of a supplier with a long name..........", position);
        (void)snprintf(name, sizeof name, "Beneficiary name %03u of a supplier, as long as allowed.....", position);
        friendly[WALLET_NAME_MAX] = 0;
        name[WALLET_NAME_MAX] = 0;
        payee_row row = {account, "BG95EXMP12341012345678", friendly, name, 0};
        if (!payee(target, &row)) {
            return false;
        }
    }
    return true;
}
