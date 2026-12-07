#include "systems/money/money/ledger/tests/ledger_model.h"

#include <string.h>

typedef struct model_ask {
    const call_request *call;
    uint16_t command;
    uint8_t flags;
    uint32_t named;
    uint32_t subject;
    uint32_t replaces;
    int32_t night;
    int32_t counted_cents;
} model_ask;

static bench_record *model_push(model_output *output, uint16_t kind, const void *fixed, uint32_t bytes) {
    bench_record *record;
    if (output->count >= BENCH_RECORDS) return NULL;
    record = &output->record[output->count++];
    memset(record, 0, sizeof *record);
    record->kind = kind;
    record->length = bytes;
    memcpy(record->bytes, fixed, bytes);
    return record;
}

static void model_tail(bench_record *record, const unsigned char *text, uint32_t bytes) {
    if (record == NULL || bytes == 0u) return;
    memcpy(record->bytes + record->length, text, bytes);
    record->length += bytes;
}

static money_answered_cash_write model_answered(const model_ask *ask, uint8_t outcome, uint8_t reason) {
    money_answered_cash_write answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *ask->call;
    answered.subject = ask->subject;
    answered.replaces = ask->replaces;
    answered.night = ask->night;
    answered.counted_cents = ask->counted_cents;
    answered.outcome = outcome;
    answered.reason = reason;
    answered.flags = ask->flags;
    return answered;
}

static void model_refuse(model_output *output, const model_ask *ask, uint8_t reason) {
    money_ledger_rejected rejected;
    money_answered_cash_write answered = model_answered(ask, MONEY_WRITE_REFUSED, reason);
    memset(&rejected, 0, sizeof rejected);
    rejected.subject = ask->named;
    rejected.night = ask->night;
    rejected.command = ask->command;
    rejected.reason = reason;
    (void)model_push(output, MONEY_LEDGER_REJECTED, &rejected, sizeof rejected);
    (void)model_push(output, MONEY_ANSWERED_CASH_WRITE, &answered, sizeof answered);
}

static void model_changed(model_output *output, const model_ask *ask, uint32_t subject) {
    model_ask changed = *ask;
    money_answered_cash_write answered;
    changed.subject = subject;
    answered = model_answered(&changed, MONEY_WRITE_CHANGED, 0);
    (void)model_push(output, MONEY_ANSWERED_CASH_WRITE, &answered, sizeof answered);
}

static bool model_call_ok(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller == 0u || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX || call->address.system == 0u) return false;
    if (call->address.system > CALL_SYSTEM_MAX || call->address.slot == 0u) return false;
    return call->address.slot <= CALL_SLOT_MAX;
}

static void model_add(const model_run *run, const money_ledger_add *add, model_output *output) {
    model_ask ask = {.call = &add->call, .command = MONEY_LEDGER_COMMAND_ADD_ENTRY, .flags = add->flags,
                     .named = add->replaces, .replaces = add->replaces, .night = add->night};
    uint8_t problem = model_add_problem(run, add);
    money_ledger_entry_added added;
    bool whole = problem == MODEL_VALID && model_utf8(run->tail + add->counterparty_bytes, add->note_bytes);
    if (problem != MODEL_VALID) {
        model_refuse(output, &ask, problem);
        return;
    }
    added = (money_ledger_entry_added){.entry = run->ledger->n_entries + 1u, .night = add->night,
                                       .amount_cents = add->amount_cents, .recorded_by = add->call.ticket.person,
                                       .replaces = add->replaces, .direction = add->direction, .kind = add->kind,
                                       .category = add->category, .till = add->till,
                                       .counterparty_bytes = add->counterparty_bytes,
                                       .note_bytes = whole ? add->note_bytes : 0u, .flags = add->flags,
                                       .text_missing = whole ? 0u : 1u};
    model_tail(model_push(output, MONEY_LEDGER_ENTRY_ADDED, &added, sizeof added), run->tail,
               (uint32_t)added.counterparty_bytes + added.note_bytes);
    model_changed(output, &ask, added.entry);
}

static void model_void(const model_run *run, const money_ledger_void *voiding, model_output *output) {
    model_ask ask = {.call = &voiding->call, .command = MONEY_LEDGER_COMMAND_VOID_ENTRY, .flags = voiding->flags,
                     .named = voiding->entry, .subject = voiding->entry};
    uint8_t problem = model_void_problem(run, voiding);
    money_ledger_entry_voided voided;
    if (problem != MODEL_VALID) {
        model_refuse(output, &ask, problem);
        return;
    }
    memset(&voided, 0, sizeof voided);
    voided.entry = voiding->entry;
    voided.voided_by = voiding->call.ticket.person;
    voided.number = (uint16_t)(run->ledger->n_voids + 1u);
    voided.flags = voiding->flags;
    voided.reason_bytes = voiding->reason_bytes;
    model_tail(model_push(output, MONEY_LEDGER_ENTRY_VOIDED, &voided, sizeof voided), run->tail, run->tail_bytes);
    model_changed(output, &ask, voiding->entry);
}

static void model_correction(const money_ledger_count_recorded *recorded, int64_t difference, model_output *output) {
    money_ledger_entry_added correction;
    memset(&correction, 0, sizeof correction);
    correction.entry = recorded->correction_entry;
    correction.night = recorded->night;
    correction.recorded_by = recorded->recorded_by;
    correction.amount_cents = (int32_t)(difference < 0 ? -difference : difference);
    correction.direction = difference < 0 ? LEDGER_SHARED_OUT : LEDGER_SHARED_IN;
    correction.kind = LEDGER_SHARED_KIND_CORRECTION;
    correction.category = LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION;
    correction.flags = LEDGER_SHARED_FLAG_FROM_COUNT;
    (void)model_push(output, MONEY_LEDGER_ENTRY_ADDED, &correction, sizeof correction);
}

static money_ledger_count_recorded model_recorded(const model_run *run, const money_ledger_count *count) {
    money_ledger_count_recorded recorded;
    bool whole = model_utf8(run->tail, run->tail_bytes);
    int64_t book = model_balance(run->ledger);
    bool settles = (count->flags & LEDGER_SHARED_COUNT_SETTLE) != 0u && count->counted_cents != book;
    memset(&recorded, 0, sizeof recorded);
    recorded.count = run->ledger->n_counts + 1u;
    recorded.night = count->night;
    recorded.counted_cents = count->counted_cents;
    recorded.recorded_by = count->call.ticket.person;
    recorded.book_cents = book;
    recorded.correction_entry = settles ? run->ledger->n_entries + 1u : 0u;
    recorded.coins_cents = count->coins_cents;
    memcpy(recorded.pieces, count->pieces, sizeof recorded.pieces);
    recorded.note_bytes = whole ? count->note_bytes : 0u;
    recorded.flags = count->flags;
    recorded.text_missing = whole ? 0u : 1u;
    return recorded;
}

static void model_count(const model_run *run, const money_ledger_count *count, model_output *output) {
    model_ask ask = {.call = &count->call, .command = MONEY_LEDGER_COMMAND_RECORD_COUNT, .flags = count->flags,
                     .night = count->night, .counted_cents = count->counted_cents};
    uint8_t problem = model_count_problem(run, count);
    money_ledger_count_recorded recorded;
    if (problem != MODEL_VALID) {
        model_refuse(output, &ask, problem);
        return;
    }
    recorded = model_recorded(run, count);
    model_tail(model_push(output, MONEY_LEDGER_COUNT_RECORDED, &recorded, sizeof recorded), run->tail,
               recorded.note_bytes);
    if (recorded.correction_entry != 0u) model_correction(&recorded, count->counted_cents - recorded.book_cents, output);
    model_changed(output, &ask, recorded.count);
}

static uint32_t model_fixed(uint16_t kind) {
    if (kind == MONEY_LEDGER_ADD) return sizeof(money_ledger_add);
    if (kind == MONEY_LEDGER_VOID) return sizeof(money_ledger_void);
    return kind == MONEY_LEDGER_COUNT ? sizeof(money_ledger_count) : 0u;
}

static void model_dispatch(const model_run *run, const bench_record *request, model_output *output) {
    money_ledger_add add;
    money_ledger_void voiding;
    money_ledger_count count;
    if (request->kind == MONEY_LEDGER_ADD) {
        memcpy(&add, request->bytes, sizeof add);
        if (model_call_ok(&add.call)) model_add(run, &add, output);
    } else if (request->kind == MONEY_LEDGER_VOID) {
        memcpy(&voiding, request->bytes, sizeof voiding);
        if (model_call_ok(&voiding.call)) model_void(run, &voiding, output);
    } else {
        memcpy(&count, request->bytes, sizeof count);
        if (model_call_ok(&count.call)) model_count(run, &count, output);
    }
}

void model_handle(const money_ledger_shared_ledger *ledger, const bench_record *request, int64_t time_us,
                  model_output *output) {
    uint32_t fixed = model_fixed(request->kind);
    model_run run = {.ledger = ledger, .seconds = time_us == INT64_MIN ? 0 : time_us / BENCH_MICROS,
                     .tail = request->bytes + fixed, .tail_bytes = request->length - fixed};
    output->count = 0;
    if (fixed == 0u || request->length < fixed) return;
    model_dispatch(&run, request, output);
}
