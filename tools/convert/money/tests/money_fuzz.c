#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "tools/convert/money/old/old_bank.h"
#include "tools/convert/money/old/old_money.h"
#include "tools/convert/money/old/old_pos.h"
#include "tools/convert/money/tests/money_fuzz_checks.h"
#include "tools/convert/money/tests/money_kit.h"

enum {
    CHUNK = 24,
    CHUNK_PAYLOAD = CHUNK - 4,
    PAYLOAD_AT = 4,
    MAX_RECORDS = 48,
    RAW_FLAGS = 0xC0,
    SHAPED_OPS = 10,
    FULL_ONE_IN = 8,
    NIGHT = 20100,
    STAMP = 1736600000,
    CLERK = 3,
    LETTERS = 26,
    ENTRIES = 64,
    REQUESTS = 64,
    TEXT_MAX = 800
};

typedef struct {
    uint8_t operation;
    uint8_t flags;
    uint8_t first;
    uint8_t second;
    const uint8_t *payload;
} chunk;

typedef struct {
    uint32_t corr;
    uint32_t entries;
    uint32_t counts;
    uint32_t requests;
    uint32_t voids;
    bool raw_used;
    bool must_stop;
    uint16_t declared[ENTRIES + 1];
} fuzz_model;

static const uint16_t STORED[] = {
    OLD_SALES_RECEIPT_SET, OLD_SALES_NIGHT_TOTALS_SET, OLD_SALES_NIGHT_TOTALS_DROPPED, OLD_SALES_TAKEN_UP_TO,
    OLD_SALES_REJECTED, OLD_FORECAST_SET, OLD_FORECAST_CLEARED, OLD_FORECAST_REJECTED, OLD_LEDGER_ENTRY_ADDED,
    OLD_LEDGER_TEXT_SET, OLD_LEDGER_ENTRY_VOIDED, OLD_LEDGER_COUNT_RECORDED, OLD_LEDGER_REJECTED, OLD_POS_ITEM_SET,
    OLD_POS_ITEM_NAMED, OLD_POS_ITEM_GONE, OLD_POS_ITEM_DROPPED, OLD_POS_GROUP_SET, OLD_POS_GROUP_DROPPED,
    OLD_POS_CHANGE_SET, OLD_POS_CHANGE_NAMED, OLD_POS_CHANGE_APPLIED, OLD_POS_CHANGE_FAILED, OLD_POS_REJECTED,
    OLD_POS_CATEGORY_SET, OLD_POS_CATEGORY_GONE, OLD_POS_CATEGORY_CHANGE_SET, OLD_POS_CATEGORY_APPLIED,
    OLD_POS_CATEGORY_FAILED, OLD_POS_CATEGORY_DROPPED, OLD_CARDPAY_SALE_SET, OLD_CARDPAY_TAKEN_UP_TO,
    OLD_CARDPAY_REJECTED, OLD_WALLET_BALANCE_SET, OLD_WALLET_BENEFICIARY_SET, OLD_WALLET_BENEFICIARY_NAMED,
    OLD_WALLET_TXN_SET, OLD_WALLET_REJECTED, OLD_PAYREQ_ADDED, OLD_PAYREQ_REASON_SET, OLD_PAYREQ_PAYMENT_MARKED,
    OLD_PAYREQ_CANCEL_RECORDED, OLD_PAYREQ_REJECTED,
};

enum { RAW_OPS = sizeof STORED / sizeof STORED[0] };

static const char IBAN[] = "GB82WEST12345698765432";
static fuzz_model model;
static char text_room[TEXT_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char letter(uint32_t owner, uint32_t index, char base) {
    return (char)(base + (char)((owner + index) % LETTERS));
}

static core_str_t text_for(uint32_t owner, uint32_t length, char base) {
    for (uint32_t index = 0; index < length && index < TEXT_MAX; index++) text_room[index] = letter(owner, index, base);
    return (core_str_t){text_room, length};
}

static void log_parts(const kit_text *shape, core_str_t text) {
    uint32_t count = (uint32_t)textparts_count(text);
    for (uint32_t index = 0; index < count && index < shape->parts; index++) {
        textparts_part_t part;
        if (!textparts_make(text, index, &part)) return;
        for (uint32_t byte = 0; byte < 4; byte++) part.owner[byte] = (uint8_t)(shape->owner >> (8u * byte));
        part.field = (uint8_t)shape->field;
        kit_log(shape->type, model.corr, &part, sizeof part);
        if (index + 1u == count && (part.n_parts & 1u) == 0) kit_log(shape->type, model.corr, &part, sizeof part);
    }
}

static uint32_t cut_parts(const chunk *part) {
    return (part->second & 8u) != 0 ? 1u : 255u;
}

static void raw(const chunk *part) {
    kit_old record = {STORED[part->operation], (part->second & 0x0Fu) == 0 ? 2 : 1, model.corr, part->payload, CONVERT_OLD_PAYLOAD_BYTES};
    model.raw_used = true;
    kit_log_raw(&record);
}

static void shaped_call(const chunk *part) {
    model.corr = kit_log_called(part->first + 1u, STAMP + (int64_t)part->second * 60);
}

static void shaped_receipt(const chunk *part) {
    old_sales_receipt_t old;
    memset(&old, 0, sizeof old);
    old.receipt = part->first + 1u;
    old.night = NIGHT + part->second % 8;
    old.complete_utc = STAMP + (int64_t)part->payload[0] * 300;
    old.cash_cents = part->payload[1] * 100;
    old.card_cents = part->payload[2] * 37;
    old.tip_cents = part->payload[3] % 50;
    old.reg = (uint8_t)(1u + part->flags % 3u);
    old.status = (uint8_t)(1u + part->payload[4] % 3u);
    old.kind = (uint8_t)(1u + part->payload[5] % 2u);
    kit_log(OLD_SALES_RECEIPT_SET, model.corr, &old, sizeof old);
}

static void shaped_totals(const chunk *part) {
    old_sales_night_totals_t old = {NIGHT + part->first % 8, 0, part->payload[0] * 1000, part->payload[1] * 100};
    uint16_t type = (part->second & 1u) != 0 ? OLD_SALES_NIGHT_TOTALS_DROPPED : OLD_SALES_NIGHT_TOTALS_SET;
    old_sales_taken_up_to_t mark = {STAMP + (int64_t)part->payload[2] * 3600};
    if ((part->second & 2u) != 0) {
        kit_log(OLD_SALES_TAKEN_UP_TO, model.corr, &mark, sizeof mark);
        return;
    }
    kit_log(type, model.corr, &old, sizeof old);
}

static void shaped_entry(const chunk *part) {
    old_ledger_entry_t old;
    uint32_t entry;
    uint16_t declared = (uint16_t)((part->first % 5u) * 70u + part->second % 3u);
    kit_text shape = {OLD_LEDGER_TEXT_SET, 0, 0, OLD_LEDGER_TEXT_ENTRY_NOTE, NULL, cut_parts(part)};
    core_str_t text;
    if (model.entries >= ENTRIES) return;
    entry = ++model.entries;
    memset(&old, 0, sizeof old);
    old.entry = entry;
    old.night = NIGHT;
    old.amount_cents = part->payload[0] * 10;
    old.recorded_by = CLERK;
    old.recorded_utc = STAMP;
    old.direction = 2;
    old.kind = 2;
    old.category = 2;
    old.note_len = declared;
    memcpy(old.counterparty, text_for(entry, part->flags % 33u, 'A').ptr, part->flags % 33u);
    model.declared[entry] = declared;
    kit_log(OLD_LEDGER_ENTRY_ADDED, model.corr, &old, sizeof old);
    text = text_for(entry, declared - (part->second % 3u == 1u ? 1u : 0u), 'a');
    shape.owner = entry;
    if (declared > 1) log_parts(&shape, text);
}

static void shaped_count(const chunk *part) {
    old_ledger_count_t old;
    uint16_t declared = (uint16_t)(part->first % 4u * 40u);
    kit_text shape = {OLD_LEDGER_TEXT_SET, 0, 0, OLD_LEDGER_TEXT_COUNT_NOTE, NULL, cut_parts(part)};
    if (model.counts >= ENTRIES) return;
    memset(&old, 0, sizeof old);
    old.count = ++model.counts;
    old.night = NIGHT;
    old.counted_cents = part->payload[0] * 100;
    old.recorded_by = CLERK;
    old.counted_utc = STAMP;
    old.book_cents = part->payload[1] * 100;
    old.note_len = declared;
    kit_log(OLD_LEDGER_COUNT_RECORDED, model.corr, &old, sizeof old);
    shape.owner = old.count;
    if (declared > 0) log_parts(&shape, text_for(old.count, declared, 'a'));
}

static void shaped_void(const chunk *part) {
    old_ledger_void_t old;
    if (model.entries == 0 || model.voids >= ENTRIES) return;
    memset(&old, 0, sizeof old);
    old.entry = 1u + part->first % model.entries;
    old.voided_by = CLERK;
    old.voided_utc = STAMP;
    old.number = (uint16_t)++model.voids;
    old.reason_len = (uint8_t)(1u + part->second % OLD_LEDGER_REASON_BYTES);
    memcpy(old.reason, text_for(old.entry, old.reason_len, 'a').ptr, old.reason_len);
    kit_log(OLD_LEDGER_ENTRY_VOIDED, model.corr, &old, sizeof old);
}

static void shaped_request(const chunk *part) {
    old_payreq_request_t old;
    kit_text shape = {OLD_PAYREQ_REASON_SET, 0, 0, OLD_PAYREQ_FIELD_REASON, NULL, cut_parts(part)};
    if (model.requests >= REQUESTS) return;
    memset(&old, 0, sizeof old);
    old.request = ++model.requests;
    old.requested_by = CLERK;
    old.requested_utc = STAMP;
    old.amount_cents = 1 + part->payload[0];
    old.due_day = NIGHT;
    old.reason_len = (uint16_t)(1u + part->first % BANK_REASON_MAX);
    old.iban_len = sizeof IBAN - 1u;
    memcpy(old.iban, IBAN, sizeof IBAN - 1u);
    kit_log(OLD_PAYREQ_ADDED, model.corr, &old, sizeof old);
    if ((part->second & 4u) != 0) model.corr = kit_log_called(CLERK, STAMP);
    shape.owner = old.request;
    log_parts(&shape, text_for(old.request * 3u, old.reason_len, 'a'));
}

static void shaped_rejected(const chunk *part) {
    old_ledger_rejected_t old = {part->first, NIGHT, (uint16_t)(OLD_LEDGER_ADD_ENTRY + part->second % 6u), 1, 0, 0};
    old_payreq_rejected_t request = {part->first + 1u, (uint16_t)(OLD_PAYREQ_REQUEST + part->second % 4u), 1, {0}};
    if ((part->flags & 1u) != 0) {
        kit_log(OLD_PAYREQ_REJECTED, model.corr, &request, sizeof request);
        return;
    }
    kit_log(OLD_LEDGER_REJECTED, model.corr, &old, sizeof old);
}

static void shaped_pos(const chunk *part) {
    old_pos_key_t old = {part->first + 1u, 0};
    kit_log((part->second & 1u) != 0 ? OLD_POS_ITEM_GONE : OLD_POS_ITEM_DROPPED, model.corr, &old, sizeof old);
}

static void broken_request(void) {
    old_payreq_request_t old;
    memset(&old, 0, sizeof old);
    old.request = ++model.requests;
    old.requested_by = CLERK;
    old.requested_utc = STAMP;
    old.amount_cents = 1;
    old.due_day = NIGHT;
    old.iban_len = sizeof IBAN - 1u;
    memcpy(old.iban, IBAN, sizeof IBAN - 1u);
    kit_log(OLD_PAYREQ_ADDED, model.corr, &old, sizeof old);
}

static void shaped_broken(const chunk *part) {
    uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES] = {0};
    old_ledger_rejected_t old = {part->first, NIGHT, (uint16_t)(OLD_LEDGER_ADD_ENTRY + 6u + part->second % 2u), 1, 0, 0};
    old_forecast_night_id_t night = {NIGHT, 0};
    model.must_stop = true;
    memcpy(payload, &night, sizeof night);
    payload[sizeof night + part->second % (sizeof payload - sizeof night)] = (uint8_t)(1u + part->flags % 255u);
    if (part->first % 3u == 0) kit_log(OLD_FORECAST_CLEARED, model.corr, payload, sizeof payload);
    if (part->first % 3u == 1) kit_log(OLD_LEDGER_REJECTED, model.corr, &old, sizeof old);
    if (part->first % 3u == 2) broken_request();
}

static void shaped(const chunk *part) {
    static void (*const OPS[SHAPED_OPS])(const chunk *) = {shaped_call, shaped_receipt, shaped_totals, shaped_entry,
                                                           shaped_count, shaped_void, shaped_request, shaped_rejected,
                                                           shaped_pos, shaped_broken};
    OPS[part->operation](part);
}

static void build(const uint8_t *data, size_t size) {
    size_t count = size / CHUNK < MAX_RECORDS ? size / CHUNK : MAX_RECORDS;
    memset(&model, 0, sizeof model);
    for (size_t index = 0; index < count; index++) {
        const uint8_t *bytes = data + index * CHUNK;
        uint8_t payload[CONVERT_OLD_PAYLOAD_BYTES];
        bool is_raw = (bytes[1] & RAW_FLAGS) == RAW_FLAGS;
        chunk part = {(uint8_t)(is_raw ? bytes[0] % RAW_OPS : bytes[0] % SHAPED_OPS), bytes[1], bytes[2], bytes[3], payload};
        for (size_t offset = 0; offset < sizeof payload; offset++) payload[offset] = bytes[PAYLOAD_AT + offset % CHUNK_PAYLOAD];
        if (is_raw) {
            raw(&part);
        } else {
            shaped(&part);
        }
    }
}

static void preset(const uint8_t *data, size_t size) {
    uint8_t choice;
    uint32_t room;
    if (size % CHUNK < 2) return;
    choice = data[size - 1u];
    room = (uint32_t)data[size - 2u] * 4u;
    if (choice % 4u == 1u) kit_money.ledger.ledger.pool_used = LEDGER_SHARED_TEXT_POOL - room;
    if (choice % 4u == 2u) kit_money.bank.bank.reasons_used = MONEY_BANK_REASON_POOL_BYTES - room;
    if (choice % 4u == 3u) kit_money.reasons.reasons.used = PAYREQ_REASON_POOL_BYTES - room;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    convert_report report;
    convert_rc result;
    bool full;
    fuzz_require(kit_reset());
    preset(data, size);
    build(data, size);
    full = fuzz_full_path(data, size);
    result = full ? kit_convert(&report) : kit_direct_convert(&report);
    fuzz_check_result(result, &report, model.raw_used, model.must_stop);
    if (result != CONVERT_OK) return 0;
    fuzz_require(full ? kit_read() > 0 : kit_direct_read() >= 0);
    fuzz_check_pools(model.raw_used);
    fuzz_check_records(model.declared, ENTRIES, model.raw_used);
    if (full) fuzz_require(kit_count(MONEY_SALES_NIGHT_FIGURES) == (int)kit_money.nights.count);
    return 0;
}
