#ifndef SYSTEMS_MONEY_BANK_BANK_ASK_TESTS_BANK_ASK_MODEL_H
#define SYSTEMS_MONEY_BANK_BANK_ASK_TESTS_BANK_ASK_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/wallet/wallet.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    MODEL_JSON_CAP = 2048,
    MODEL_TEXT_CAP = 256,
    MODEL_SELECTORS = 20,
    MODEL_TIMES = 12,
    MODEL_IDS_MOST = 17,
    MODEL_IDS_JSON = 224,
    MODEL_DAY_JSON = 16,
    MODEL_DATES = 7
};

enum { MODEL_ABSENT = 0, MODEL_GOOD, MODEL_WRONG };

enum { MODEL_CARD = 0, MODEL_WALLET, MODEL_REQUEST, MODEL_LIST, MODEL_MARK, MODEL_CANCEL, MODEL_TOOLS };

enum { MODEL_DATE = 0, MODEL_FROM, MODEL_UNTIL, MODEL_DUE, MODEL_PAID, MODEL_WALLET_FROM, MODEL_WALLET_UNTIL };

typedef struct model_pick {
    const char *json;
    int64_t number;
    const char *text;
    uint8_t shape;
    uint8_t reserved[7];
} model_pick;

typedef struct model_key {
    const char *json;
    const char *shown;
} model_key;

typedef struct model_ids {
    char json[MODEL_IDS_JSON];
    uint32_t ids[MODEL_IDS_MOST];
    uint8_t count;
    uint8_t shape;
    uint8_t reserved[2];
} model_ids;

typedef struct model_time {
    int64_t time_us;
    int32_t today;
    int32_t tonight;
} model_time;

typedef struct model_world {
    const money_bank_bank *bank;
    const money_invoices_slice *invoices;
    const money_ledger_shared_ledger *ledger;
    const wallet_book *wallet;
    int32_t today;
    int32_t tonight;
} model_world;

typedef struct model_call {
    uint16_t tool;
    bool unknown_first;
    const model_key *unknown;
    model_pick dates[MODEL_DATES];
    char date_json[MODEL_DATES][MODEL_DAY_JSON];
    const model_pick *offset;
    const model_pick *archived;
    const model_pick *payee;
    const model_pick *iban;
    const model_pick *amount;
    const model_pick *reason;
    const model_pick *status;
    const model_pick *request;
    model_ids invoices;
} model_call;

typedef struct model_expect {
    uint16_t kind;
    uint16_t reserved;
    uint32_t bytes;
    unsigned char payload[sizeof(bank_answered_requests) + MODEL_TEXT_CAP];
} model_expect;

typedef struct model_text {
    char text[MODEL_TEXT_CAP];
    size_t length;
    bool failed;
} model_text;

extern const model_time bank_ask_model_times[MODEL_TIMES];

void bank_ask_model_choose(model_call *call, const model_world *world, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]);
uint32_t bank_ask_model_json(const model_call *call, char *json, size_t capacity);
void bank_ask_model_expect_of(const model_call *call, const call_request *prefix, const model_world *world, model_expect *want);
void bank_ask_model_day_text(int64_t day, char *text, size_t capacity);
void bank_ask_model_fail(model_text *text, const char *message);
void model_fail_day(model_text *text, const char *before, int64_t day, const char *after);
void model_fail_number(model_text *text, const char *before, uint64_t number, const char *after);
void bank_ask_model_put(model_expect *want, uint16_t kind, const void *fixed, size_t fixed_bytes);
void model_unknown(model_text *text, const model_call *call);
void bank_ask_model_append(model_expect *want, const char *text, size_t length);
void model_put_requests(model_expect *want, const call_request *prefix, bank_answered_requests *answered,
                        const model_text *text);
void model_request_payment(const model_call *call, const call_request *prefix, const model_world *world,
                           model_expect *want);

#endif
