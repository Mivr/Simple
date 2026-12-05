#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/money/src/money_convert_internal.h"

static const char LEDGER_POOL[] = "ledger_pool_bytes";
static const char REASON_POOL[] = "reason_pool_bytes";
static const char REASON_SET_POOL[] = "reason_set_pool_bytes";

bool money_convert_zero(const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

convert_rc money_convert_stop(convert *frame, uint16_t kind, const char *field, uint64_t value) {
    frame->report.system = MONEY_CONVERT_SYSTEM;
    frame->report.kind = kind;
    frame->report.field = field;
    frame->report.in_tail = false;
    frame->report.value = value;
    return CONVERT_MAPPING;
}

static void fold_into(const ev_module *module, void *state, const ev_head *head, const unsigned char *payload) {
    for (uint16_t index = 0; index < module->selector_count; index++) {
        const ev_selector *selector = &module->selectors[index];
        for (uint16_t fold = 0; fold < selector->fold_count; fold++) {
            if (selector->folds[fold].kind != head->kind) continue;
            selector->folds[fold].fold((unsigned char *)state + selector->offset, head, payload);
        }
    }
}

static void shadow(money_convert *money, const ev_head *head) {
    uint16_t scope = (uint16_t)(head->kind / EV_SCOPE_KINDS);
    if (scope == MONEY_SCOPE) fold_into(&money_ledger_shared_module, &money->ledger, head, money->payload);
    if (scope != BANK_SCOPE) return;
    fold_into(&money_bank_module, &money->bank, head, money->payload);
    fold_into(&payreq_module, &money->reasons, head, money->payload);
}

static int32_t night_named(uint16_t kind, const unsigned char *payload) {
    int32_t night = 0;
    if (kind == MONEY_SALES_RECEIPT_SET) memcpy(&night, payload + offsetof(money_sales_receipt, night), sizeof night);
    if (kind == MONEY_SALES_NIGHT_TOTALS_SET || kind == MONEY_SALES_NIGHT_TOTALS_DROPPED) memcpy(&night, payload, sizeof night);
    return night;
}

static void touch(money_convert_nights *nights, const ev_head *head, const unsigned char *payload) {
    int32_t night = night_named(head->kind, payload);
    uint32_t index;
    if (night < MONEY_NIGHT_MIN || night > MONEY_NIGHT_MAX) return;
    index = (uint32_t)(night - MONEY_NIGHT_MIN);
    if (nights->touched[index] == 0) nights->count++;
    nights->touched[index] = 1;
    nights->time_us[index] = head->time_us;
}

static uint64_t pool_needed(const money_convert *money, const money_convert_out *out, uint64_t *capacity, const char **name) {
    *capacity = LEDGER_SHARED_TEXT_POOL;
    *name = LEDGER_POOL;
    if (out->kind == BANK_PAYREQ_ADDED) {
        *capacity = MONEY_BANK_REASON_POOL_BYTES;
        *name = REASON_POOL;
        return (uint64_t)money->bank.bank.reasons_used + out->text_bytes;
    }
    if (out->kind == BANK_PAYREQ_REASON_SET) {
        *capacity = PAYREQ_REASON_POOL_BYTES;
        *name = REASON_SET_POOL;
        return (uint64_t)money->reasons.reasons.used + out->text_bytes;
    }
    return (uint64_t)money->ledger.ledger.pool_used + out->text_bytes;
}

static convert_rc check_pool(const money_convert *money, convert *frame, const money_convert_out *out) {
    uint64_t capacity = 0;
    const char *name = NULL;
    uint64_t needed;
    if (out->text_bytes == 0) return CONVERT_OK;
    needed = pool_needed(money, out, &capacity, &name);
    if (needed <= capacity) return CONVERT_OK;
    (void)money_convert_stop(frame, out->kind, name, needed);
    frame->report.in_tail = true;
    return CONVERT_MAPPING;
}

convert_rc money_convert_emit(money_convert *money, convert *frame, const money_convert_out *out) {
    convert_event event = {MONEY_CONVERT_SYSTEM, out->kind, out->bytes, money->payload, out->time, out->when};
    ev_head written;
    convert_rc result = check_pool(money, frame, out);
    if (result != CONVERT_OK) return result;
    result = convert_emit(frame, &event, &written);
    if (result != CONVERT_OK) return result;
    shadow(money, &written);
    touch(&money->nights, &written, money->payload);
    return CONVERT_OK;
}

convert_rc money_convert_rules(money_convert *money, convert *frame, uint16_t kind, uint32_t bytes) {
    money_convert_out out = {kind, bytes, CONVERT_TIME_RULES, 0, 0};
    return money_convert_emit(money, frame, &out);
}
