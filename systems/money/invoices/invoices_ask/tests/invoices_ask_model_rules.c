#include <stdio.h>
#include <string.h>

#include "systems/money/invoices/invoices_ask/tests/invoices_ask_model.h"

static const char only_read[] = ": give reading fields only with outcome read.";

uint32_t invoices_ask_model_used(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

static void fail(model_run *run, const char *first, const char *second) {
    if (run->failed) return;
    run->failed = true;
    (void)snprintf(run->text, sizeof run->text, "%s%s", first, second == NULL ? "" : second);
}

static void fail_number(model_run *run, const char *before, int64_t number, const char *after) {
    if (run->failed) return;
    run->failed = true;
    (void)snprintf(run->text, sizeof run->text, "%s%lld%s", before, (long long)number, after);
}

static bool good(const model_pick *pick) {
    return pick != NULL && pick->shape != MODEL_WRONG && pick->shape != MODEL_CLEAR;
}

static void check_exists(model_run *run, const model_slot *slot, const model_pick *pick) {
    uint32_t number = (uint32_t)pick->number;
    if (!run->call->bound) return;
    if (slot->role == MODEL_ROLE_INVOICE && number > invoices_ask_model_used(run->state->invoices->n_records, MONEY_INVOICES_CAP)) {
        fail_number(run, "invoice_id: no invoice ", pick->number, ".");
    }
    if (slot->role == MODEL_ROLE_ENTRY && number > invoices_ask_model_used(run->state->ledger->n_entries, LEDGER_SHARED_ENTRIES_CAP)) {
        fail_number(run, "cash_entry_id: no entry ", pick->number, " in the cash ledger.");
    }
}

static bool read_only(const model_slot *slot) {
    return slot->role == MODEL_ROLE_VALUE || slot->role == MODEL_ROLE_READ_ONLY;
}

static void note_value(model_run *run, uint8_t index, const model_pick *pick) {
    uint8_t field = (uint8_t)(index - (run->call->tool == MODEL_TOOL_READING ? 3u : 1u));
    run->given |= (uint16_t)(1u << field);
    if (field < MODEL_WORDS) run->words[field] = pick->shape == MODEL_CLEAR ? "" : pick->text;
    else run->numbers[field] = pick->shape == MODEL_CLEAR ? 0 : pick->number;
}

static void take(model_run *run, uint8_t index, const model_slot *slot, const model_pick *pick) {
    if (slot->role == MODEL_ROLE_VALUE) note_value(run, index, pick);
    if (slot->role == MODEL_ROLE_OUTCOME) run->outcome = (uint8_t)pick->number;
    if (strcmp(slot->name, "confidence") == 0) run->confidence = (uint32_t)pick->number;
    if (strcmp(slot->name, "needs_review") == 0) run->review = (uint16_t)pick->number;
    if (strcmp(slot->name, "extractors") == 0) run->flags |= (uint8_t)pick->number;
    run->seen[index] = pick;
}

static bool refused(model_run *run, const model_slot *slot, const model_pick *pick) {
    bool reading = run->call->tool == MODEL_TOOL_READING;
    if (reading && read_only(slot) && run->outcome != INVOICES_READ) {
        fail(run, slot->name, only_read);
        return true;
    }
    if (pick->shape == MODEL_WRONG || (pick->shape == MODEL_CLEAR && !run->clearing)) {
        fail(run, slot->name, pick->text);
        return true;
    }
    return false;
}

static void judge(model_run *run, uint8_t index) {
    const model_slot *slot = model_slot_at(run->call->tool, index);
    const model_pick *pick = run->call->picks[index];
    if (pick == NULL) {
        if (slot->missing != NULL) fail(run, slot->missing, NULL);
        return;
    }
    if (refused(run, slot, pick)) return;
    if (slot->role == MODEL_ROLE_INVOICE || slot->role == MODEL_ROLE_ENTRY) check_exists(run, slot, pick);
    if (!run->failed) take(run, index, slot, pick);
}

static void cross_reading(model_run *run, uint8_t index) {
    const model_slot *slot = model_slot_at(run->call->tool, index);
    if (slot->role == MODEL_ROLE_REASON && run->seen[2] == NULL && run->outcome != INVOICES_READ) {
        fail(run, "reason: required unless outcome is read.", NULL);
    }
}

static void cross_list(model_run *run, uint8_t index) {
    if (index != 2u || !good(run->seen[1]) || !good(run->seen[2])) return;
    if (run->seen[2]->number < run->seen[1]->number) fail(run, "to_date: must not be before from_date.", NULL);
}

static bool at_last(const model_run *run, uint8_t index) {
    return index + 1u == model_slot_count(run->call->tool);
}

static void cross_get(model_run *run, uint8_t index) {
    if (at_last(run, index) && good(run->seen[0]) == good(run->seen[1])) fail(run, "give either invoice_id or md5.", NULL);
}

static void cross_correct(model_run *run, uint8_t index) {
    if (at_last(run, index) && run->given == 0u) fail(run, "give at least one field to correct.", NULL);
}

static void cross_link(model_run *run, uint8_t index) {
    if (at_last(run, index) && good(run->seen[1]) == good(run->seen[2])) {
        fail(run, "give either cash_entry_id or paid_elsewhere.", NULL);
    }
}

static void cross_none(model_run *run, uint8_t index) {
    (void)run;
    (void)index;
}

static void cross_rules(model_run *run, uint8_t index) {
    static void (*const rules[MODEL_TOOLS])(model_run *, uint8_t) = {
        cross_none, cross_none, cross_reading, cross_list, cross_get, cross_correct, cross_link, cross_none, cross_none};
    rules[run->call->tool](run, index);
}

void invoices_ask_model_put(model_expect *want, uint16_t kind, const void *fixed, uint32_t fixed_bytes) {
    memset(want, 0, sizeof *want);
    want->kind = kind;
    memcpy(want->payload, fixed, fixed_bytes);
    want->bytes = fixed_bytes;
}

void invoices_ask_model_append(model_expect *want, const char *text, size_t length) {
    if (text == NULL || length == 0u || want->bytes + length > sizeof want->payload) return;
    memcpy(want->payload + want->bytes, text, length);
    want->bytes += (uint32_t)length;
}

static void closing(const model_run *run, uint8_t outcome, const char *text, model_expect *want) {
    invoices_answered_files filed = {.call = *run->prefix, .outcome = outcome, .text_bytes = (uint16_t)strlen(text)};
    invoices_answered_list listed = {.call = *run->prefix, .outcome = outcome, .text_bytes = (uint16_t)strlen(text)};
    if (run->call->tool >= MODEL_TOOL_LIST) invoices_ask_model_put(want, INVOICES_ANSWERED_LIST, &listed, sizeof listed);
    else invoices_ask_model_put(want, INVOICES_ANSWERED_FILES, &filed, sizeof filed);
    invoices_ask_model_append(want, text, strlen(text));
}

void invoices_ask_model_expect_of(const model_call *call, const call_request *prefix, const model_state *state, model_expect *want) {
    static model_run run;
    memset(&run, 0, sizeof run);
    run.call = call;
    run.state = state;
    run.prefix = prefix;
    run.clearing = call->tool == MODEL_TOOL_CORRECT;
    if (call->unknown) fail(&run, "unknown argument: zz_extra.", NULL);
    for (uint8_t index = 0; index < model_slot_count(call->tool) && !run.failed; index++) {
        judge(&run, index);
        cross_rules(&run, index);
    }
    if (run.failed) closing(&run, INVOICES_OUTCOME_BAD_ARGUMENTS, run.text, want);
    else if (!call->bound) closing(&run, INVOICES_OUTCOME_BROKEN, "the invoice list is not available.", want);
    else invoices_ask_model_answer(&run, want);
}
