#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/invoices/watch/tests/watch_direct.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum {
    KINDS = 8192,
    REFS = 8192,
    INSTANCES = 16,
    STEP_BYTES = 65536,
    SINK_BYTES = 4096,
    SINK_EVENTS = 8,
    FILL_BYTE = 0xA5,
    NO_EMIT = -1
};

typedef struct direct_event {
    ev_head head;
    uint32_t offset;
    bool committed;
} direct_event;

static watch_state watch_instance_state;
static money_invoices_state invoices_state;
static money_bank_state bank_state;
static money_ledger_shared_state ledger_state;
static evplan plan;
static evplan_kind kinds[KINDS];
static evplan_ref refs[REFS];
static evplan_instance instances[INSTANCES];
static const evplan_instance *watch_row;
static _Alignas(8) unsigned char sink_bytes[SINK_BYTES];
static direct_event events[SINK_EVENTS];
static uint32_t event_count;
static uint32_t sink_used;
static bool sink_sound;
static const ev_handler *sink_row;
static uint16_t emit_counts[EV_MAX_EMITS];
static bool reads_dropped;

static const ev_bind watch_binds[] = {{WATCH_BIND_PAYREQ_ADDED, BANK_PAYREQ_ADDED},
                                     {WATCH_BIND_PAYMENT_MARKED, BANK_PAYREQ_PAYMENT_MARKED},
                                     {WATCH_BIND_CANCEL_RECORDED, BANK_PAYREQ_CANCEL_RECORDED},
                                     {WATCH_BIND_LEDGER_ADDED, MONEY_LEDGER_ENTRY_ADDED},
                                     {WATCH_BIND_LEDGER_VOIDED, MONEY_LEDGER_ENTRY_VOIDED}};

static const ev_instance invoices_instances[] = {
    {.module = &watch_module, .state = &watch_instance_state, .state_bytes = sizeof watch_instance_state,
     .binds = watch_binds, .bind_count = sizeof watch_binds / sizeof watch_binds[0]},
};

static const ev_subsystem subsystems[] = {
    {.name = "money", .catalog = &money_catalog},
    {.name = "pos", .catalog = &pos_catalog},
    {.name = "bank", .catalog = &bank_catalog},
    {.name = "invoices", .catalog = &invoices_catalog, .instances = invoices_instances, .instance_count = 1},
    {.name = "books", .catalog = &books_catalog},
};

static const ev_instance shared[] = {
    {.module = &money_invoices_module, .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &money_bank_module, .state = &bank_state, .state_bytes = sizeof bank_state},
    {.module = &money_ledger_shared_module, .state = &ledger_state, .state_bytes = sizeof ledger_state},
};

static const ev_kind_ref inputs[] = {{INVOICES_CLOCK_TICK, &clock_tick_entry}};

static const ev_system money = {.name = "money", .subsystems = subsystems, .subsystem_count = 5,
                                .foreign = &money_foreign, .shared = shared, .shared_count = 3, .inputs = inputs,
                                .input_count = 1, .step_bytes = STEP_BYTES};

static const ev_system *const systems[] = {&money};

static const ev_application application = {.name = "money_watch", .systems = systems, .system_count = 1};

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
    *bytes = 0;
    return NULL;
}

static void sink_reset(const ev_handler *row) {
    sink_row = row;
    event_count = 0;
    sink_used = 0;
    sink_sound = true;
    memset(emit_counts, 0, sizeof emit_counts);
}

static const evplan_instance *find_watch(void) {
    for (uint16_t number = 0; number < evplan_instance_count(&plan, 0); number++) {
        const evplan_instance *row = evplan_instance_at(&plan, 0, number);
        if (row != NULL && row->module == &watch_module) return row;
    }
    return NULL;
}

void watch_direct_reset(void) {
    memset(&watch_instance_state, 0, sizeof watch_instance_state);
    memset(&invoices_state, 0, sizeof invoices_state);
    memset(&bank_state, 0, sizeof bank_state);
    memset(&ledger_state, 0, sizeof ledger_state);
    reads_dropped = false;
    sink_reset(NULL);
}

evplan_rc watch_direct_open(evwire_report *report) {
    evplan_args args = {.application = &application, .mode = EVWIRE_BENCH,
                        .tables = {kinds, KINDS, refs, REFS, instances, INSTANCES}};
    evplan_rc result;
    watch_direct_reset();
    result = evplan_build(&plan, &args, report);
    watch_row = result == EVPLAN_OK ? find_watch() : NULL;
    return result;
}

const evplan_instance *watch_direct_instance(void) {
    return watch_row;
}

watch_state *direct_watch(void) {
    return &watch_instance_state;
}

money_invoices_slice *watch_direct_invoices(void) {
    return &invoices_state.invoices;
}

money_bank_bank *watch_direct_bank(void) {
    return &bank_state.bank;
}

money_ledger_shared_ledger *watch_direct_ledger(void) {
    return &ledger_state.ledger;
}

static const ev_handler *handler_row(uint16_t kind) {
    for (uint16_t row = 0; row < watch_module.handler_count; row++) {
        if (watch_module.handlers[row].kind == kind) return &watch_module.handlers[row];
    }
    return NULL;
}

bool watch_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_handler *row = handler_row(kind);
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit, .scratch = sink_scratch, .host = NULL};
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    ev_view view;
    sink_reset(row);
    if (row == NULL || watch_row == NULL || bytes < row->least || bytes < row->entry->fixed_bytes) return false;
    view = watch_row->view;
    if (reads_dropped) view.read_count = 0;
    view.tail = (const unsigned char *)payload + row->entry->fixed_bytes;
    view.tail_bytes = bytes - row->entry->fixed_bytes;
    row->handle(&view, &head, payload, &out);
    return true;
}

bool watch_direct_tick(int64_t time_us) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    return watch_direct_handle(INVOICES_CLOCK_TICK, &tick, sizeof tick, time_us);
}

uint32_t watch_direct_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed && events[index].head.kind == kind) found++;
    }
    return found;
}

bool watch_direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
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

bool watch_direct_sound(void) {
    return sink_sound && (event_count == 0 || events[event_count - 1u].committed);
}

uint32_t watch_direct_total(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < event_count; index++) {
        if (events[index].committed) found++;
    }
    return found;
}

void watch_direct_drop_reads(bool dropped) {
    reads_dropped = dropped;
}
