#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/payreq/tests/payreq_direct.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum {
    KINDS = 8192,
    REFS = 8192,
    INSTANCES = 16,
    STEP_BYTES = 65536,
    SINK_BYTES = 65536,
    SINK_EVENTS = 64,
    PACKED_BYTES = 512,
    FILL_BYTE = 0xA5,
    NO_EMIT = -1
};

typedef struct direct_event {
    ev_head head;
    uint32_t offset;
    bool committed;
} direct_event;

static payreq_state payreq_instance_state;
static money_bank_state bank_state;
static money_invoices_state invoices_state;
static money_ledger_shared_state ledger_state;
static money_sales_shared_state sales_state;
static evplan plan;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static const evplan_instance *payreq_row;
static _Alignas(8) unsigned char sink_bytes[SINK_BYTES];
static _Alignas(8) unsigned char packed[PACKED_BYTES];
static _Alignas(8) unsigned char sink_scratch_room[sizeof(payreq_raises)];
static direct_event events[SINK_EVENTS];
static uint32_t event_count;
static uint32_t sink_used;
static bool sink_sound;
static const ev_handler *sink_row;
static uint16_t emit_counts[EV_MAX_EMITS];
static bool reads_dropped;

static const ev_bind payreq_binds[] = {{PAYREQ_BIND_RECEIPT_SET, MONEY_SALES_RECEIPT_SET},
                                       {PAYREQ_BIND_NIGHT_TOTALS_SET, MONEY_SALES_NIGHT_TOTALS_SET},
                                       {PAYREQ_BIND_NIGHT_TOTALS_DROPPED, MONEY_SALES_NIGHT_TOTALS_DROPPED},
                                       {PAYREQ_BIND_TAKEN_UP_TO, MONEY_SALES_TAKEN_UP_TO},
                                       {PAYREQ_BIND_SALES_REJECTED, MONEY_SALES_REJECTED}};

static const ev_instance bank_instances[] = {
    {.module = &payreq_module, .state = &payreq_instance_state, .state_bytes = sizeof payreq_instance_state,
     .binds = payreq_binds, .bind_count = sizeof payreq_binds / sizeof payreq_binds[0]},
};

static const ev_subsystem subsystems[] = {
    {.name = "money", .catalog = &money_catalog},
    {.name = "pos", .catalog = &pos_catalog},
    {.name = "bank", .catalog = &bank_catalog, .instances = bank_instances, .instance_count = 1},
    {.name = "invoices", .catalog = &invoices_catalog},
    {.name = "books", .catalog = &books_catalog},
};

static const ev_instance shared[] = {
    {.module = &money_bank_module, .state = &bank_state, .state_bytes = sizeof bank_state},
    {.module = &money_invoices_module, .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &money_ledger_shared_module, .state = &ledger_state, .state_bytes = sizeof ledger_state},
    {.module = &money_sales_shared_module, .state = &sales_state, .state_bytes = sizeof sales_state},
};

static const ev_kind_ref inputs[] = {
    {BANK_PAYREQ_REQUEST, &bank_payreq_request_entry},
    {BANK_PAYREQ_MARK_PAID, &bank_payreq_mark_paid_entry},
    {BANK_PAYREQ_CANCEL, &bank_payreq_cancel_entry},
    {BANK_CLOCK_TICK, &clock_tick_entry},
};

static const ev_system money = {.name = "money", .subsystems = subsystems, .subsystem_count = 5,
                                .foreign = &money_foreign, .shared = shared, .shared_count = 4, .inputs = inputs,
                                .input_count = 4, .step_bytes = STEP_BYTES};

static const ev_system *const systems[] = {&money};

static const ev_application application = {.name = "money_payreq", .systems = systems, .system_count = 1};

static int32_t emit_index(uint16_t kind) {
    for (uint16_t index = 0; sink_row != NULL && index < sink_row->emit_count; index++) {
        if (sink_row->emits[index].kind == kind) return index;
    }
    return NO_EMIT;
}

static bool sink_room(int32_t index, uint32_t aligned) {
    if (index == NO_EMIT || event_count >= SINK_EVENTS || aligned > SINK_BYTES - sink_used) return false;
    return emit_counts[index] < sink_row->emits[index].most;
}

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    int32_t index = emit_index(kind);
    uint32_t aligned = (len + 7u) & ~7u;
    (void)out;
    if (event_count > 0 && !events[event_count - 1u].committed) sink_sound = false;
    if (!sink_room(index, aligned)) {
        sink_sound = false;
        return NULL;
    }
    emit_counts[index]++;
    events[event_count] = (direct_event){.head = {.len = len, .kind = kind, .seq = event_count + 1u}, .offset = sink_used};
    memset(sink_bytes + sink_used, FILL_BYTE, aligned);
    sink_used += aligned;
    event_count++;
    return sink_bytes + events[event_count - 1u].offset;
}

static void sink_commit(ev_out *out) {
    direct_event *event = event_count == 0 ? NULL : &events[event_count - 1u];
    const ev_entry *entry;
    (void)out;
    if (event == NULL || event->committed) {
        sink_sound = false;
        return;
    }
    event->committed = true;
    entry = sink_row->emits[emit_index(event->head.kind)].entry;
    if (evcat_layout(entry, sink_bytes + event->offset, event->head.len) != EVCAT_VALID) sink_sound = false;
    if (evcat_values(entry, sink_bytes + event->offset, event->head.len) != EVCAT_VALID) sink_sound = false;
}

static void *sink_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    memset(sink_scratch_room, 0, sizeof sink_scratch_room);
    *bytes = sizeof sink_scratch_room;
    return sink_scratch_room;
}

static void sink_reset(const ev_handler *row) {
    sink_row = row;
    event_count = 0;
    sink_used = 0;
    sink_sound = true;
    memset(emit_counts, 0, sizeof emit_counts);
}

static const evplan_instance *find_payreq(void) {
    for (uint16_t number = 0; number < evplan_instance_count(&plan, 0); number++) {
        const evplan_instance *row = evplan_instance_at(&plan, 0, number);
        if (row != NULL && row->module == &payreq_module) return row;
    }
    return NULL;
}

void payreq_direct_reset(void) {
    memset(&payreq_instance_state, 0, sizeof payreq_instance_state);
    memset(&bank_state, 0, sizeof bank_state);
    memset(&invoices_state, 0, sizeof invoices_state);
    memset(&ledger_state, 0, sizeof ledger_state);
    memset(&sales_state, 0, sizeof sales_state);
    reads_dropped = false;
    sink_reset(NULL);
}

evplan_rc direct_open(evwire_report *report) {
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    evplan_rc result;
    payreq_direct_reset();
    result = evplan_build(&plan, &args, report);
    payreq_row = result == EVPLAN_OK ? find_payreq() : NULL;
    reads_dropped = false;
    sink_reset(NULL);
    return result;
}

const evplan *direct_plan(void) {
    return &plan;
}

const evplan_instance *payreq_direct_instance(void) {
    return payreq_row;
}

payreq_state *direct_payreq(void) {
    return &payreq_instance_state;
}

money_bank_bank *payreq_direct_bank(void) {
    return &bank_state.bank;
}

money_invoices_slice *payreq_direct_invoices(void) {
    return &invoices_state.invoices;
}

money_ledger_shared_ledger *direct_ledger(void) {
    return &ledger_state.ledger;
}

money_sales_shared_sales *payreq_direct_sales(void) {
    return &sales_state.sales;
}

static const ev_handler *handler_row(uint16_t kind) {
    for (uint16_t row = 0; row < payreq_module.handler_count; row++) {
        if (payreq_module.handlers[row].kind == kind) return &payreq_module.handlers[row];
    }
    return NULL;
}

bool payreq_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_handler *row = handler_row(kind);
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit, .scratch = sink_scratch, .host = NULL};
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    ev_view view;
    sink_reset(row);
    if (row == NULL || payreq_row == NULL || bytes < row->least || bytes < row->entry->fixed_bytes) return false;
    view = payreq_row->view;
    if (reads_dropped) view.read_count = 0;
    view.tail = (const unsigned char *)payload + row->entry->fixed_bytes;
    view.tail_bytes = bytes - row->entry->fixed_bytes;
    row->handle(&view, &head, payload, &out);
    return true;
}

bool direct_ask(const bank_payreq_request *request, const char *reason) {
    uint32_t bytes = bench_pack_request(request, reason, packed);
    return payreq_direct_handle(BANK_PAYREQ_REQUEST, packed, bytes, bench_us(BENCH_NOW_S));
}

uint32_t payreq_direct_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed && events[index].head.kind == kind) found++;
    }
    return found;
}

bool payreq_direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (!events[index].committed || events[index].head.kind != kind) continue;
        if (found++ != nth) continue;
        *head = events[index].head;
        *payload = sink_bytes + events[index].offset;
        return true;
    }
    return false;
}

bool payreq_direct_sound(void) {
    return sink_sound && (event_count == 0 || events[event_count - 1u].committed);
}

void payreq_direct_drop_reads(bool dropped) {
    reads_dropped = dropped;
}

bool direct_answered(bank_answered_requests *answered) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(answered, 0, sizeof *answered);
    if (payreq_direct_count(BANK_ANSWERED_REQUESTS) != 1) return false;
    if (!payreq_direct_output(BANK_ANSWERED_REQUESTS, 0, &head, &payload)) return false;
    memcpy(answered, payload, sizeof *answered);
    return true;
}

bool direct_refused_with(uint8_t reason) {
    bank_answered_requests answered;
    bank_payreq_rejected rejected;
    ev_head head;
    const unsigned char *payload = NULL;
    if (!payreq_direct_sound() || payreq_direct_count(BANK_PAYREQ_ADDED) != 0 || payreq_direct_count(INVOICES_SET_PAYMENT) != 0) return false;
    if (!payreq_direct_output(BANK_PAYREQ_REJECTED, 0, &head, &payload)) return false;
    memcpy(&rejected, payload, sizeof rejected);
    if (rejected.reason != reason || !direct_answered(&answered)) return false;
    return answered.outcome == BANK_OUTCOME_REFUSED && answered.module_reason == reason && answered.refusal == 0;
}

uint32_t payreq_direct_total(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed && events[index].head.kind != BANK_CLOCK_WAKE) found++;
    }
    return found;
}
