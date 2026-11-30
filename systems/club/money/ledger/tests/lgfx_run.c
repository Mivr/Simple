#include <string.h>

#include "systems/club/money/ledger/tests/lgfx.h"

enum { LGFX_TYPES = 32, LGFX_SLICES = LEDGER_TEXTS_SLICE + 1 };

static ev_t g_out[LGFX_FACTS];
static unsigned g_n_out;
static ev_t g_log[LGFX_LOG_CAP];
static size_t g_n_log;
static uint8_t g_last_reason;
static ev_type_t g_types[LGFX_TYPES];
static rx_fold_desc_t g_folds[2];
static rx_reactor_desc_t g_reactors[1];

unsigned lgfx_react(const lgfx_store_t *store, const ev_t *command, ev_t *out, uint8_t cap) {
    const void *slices[2] = {&store->ledger, &store->texts};
    rx_emit_t emit = {out, 0, cap};
    ledger_react(slices, command, &emit);
    return emit.n;
}

void lgfx_fold(lgfx_store_t *store, const ev_t *fact) {
    ledger_fold(&store->ledger, fact);
    ledger_texts_fold(&store->texts, fact);
    if (g_n_log < LGFX_LOG_CAP) g_log[g_n_log++] = *fact;
}

unsigned lgfx_send(lgfx_store_t *store, uint16_t type, const void *payload, size_t bytes) {
    ev_t command = lgfx_ev(type, payload, bytes);
    unsigned slot;
    g_n_out = lgfx_react(store, &command, g_out, LEDGER_MAX_EMIT);
    g_last_reason = g_n_out == 0 ? LGFX_NO_FACT : lgfx_reason(&g_out[0]);
    for (slot = 0; slot < g_n_out && slot < LGFX_FACTS; slot++) lgfx_fold(store, &g_out[slot]);
    return g_n_out;
}

const ev_t *lgfx_fact(unsigned slot) {
    return slot < g_n_out && slot < LGFX_FACTS ? &g_out[slot] : NULL;
}

uint8_t lgfx_reason(const ev_t *fact) {
    ledger_rejected_t rejected;
    if (fact == NULL || !ev_get(fact, lgfx_row(LEDGER_REJECTED), &rejected, sizeof rejected)) return LGFX_NO_FACT;
    return rejected.reason;
}

uint8_t lgfx_last_reason(void) {
    return g_last_reason;
}

ledger_rejected_t lgfx_rejected(const ev_t *fact) {
    ledger_rejected_t rejected;
    if (fact == NULL || !ev_get(fact, lgfx_row(LEDGER_REJECTED), &rejected, sizeof rejected)) {
        memset(&rejected, 0xEE, sizeof rejected);
    }
    return rejected;
}

ledger_entry_t lgfx_added(const ev_t *fact) {
    ledger_entry_t entry;
    if (fact == NULL || !ev_get(fact, lgfx_row(LEDGER_ENTRY_ADDED), &entry, sizeof entry)) {
        memset(&entry, 0xEE, sizeof entry);
    }
    return entry;
}

ledger_count_t lgfx_counted(const ev_t *fact) {
    ledger_count_t count;
    if (fact == NULL || !ev_get(fact, lgfx_row(LEDGER_COUNT_RECORDED), &count, sizeof count)) {
        memset(&count, 0xEE, sizeof count);
    }
    return count;
}

ledger_void_t lgfx_voided(const ev_t *fact) {
    ledger_void_t voiding;
    if (fact == NULL || !ev_get(fact, lgfx_row(LEDGER_ENTRY_VOIDED), &voiding, sizeof voiding)) {
        memset(&voiding, 0xEE, sizeof voiding);
    }
    return voiding;
}

textparts_part_t lgfx_text_set(const ev_t *fact) {
    textparts_part_t part;
    if (fact == NULL || !ev_get(fact, lgfx_row(LEDGER_TEXT_SET), &part, sizeof part)) memset(&part, 0xEE, sizeof part);
    return part;
}

static uint32_t added_id(void) {
    const ev_t *fact = lgfx_fact(0);
    if (fact == NULL || fact->h.type != LEDGER_ENTRY_ADDED) return 0;
    return lgfx_added(fact).entry;
}

uint8_t lgfx_refusal(lgfx_store_t *store, uint16_t type, const void *payload, size_t bytes) {
    if (lgfx_send(store, type, payload, bytes) != 1) return LGFX_NO_FACT;
    return lgfx_reason(&g_out[0]);
}

uint32_t lgfx_add(lgfx_store_t *store, const ledger_entry_t *entry) {
    (void)lgfx_send(store, LEDGER_ADD_ENTRY, entry, sizeof *entry);
    return added_id();
}

uint32_t lgfx_add_cash(lgfx_store_t *store, uint8_t direction, int32_t amount_cents, int32_t night) {
    ledger_entry_t entry = lgfx_entry(direction, amount_cents, night);
    return lgfx_add(store, &entry);
}

uint32_t lgfx_import(lgfx_store_t *store, const ledger_entry_t *entry) {
    (void)lgfx_send(store, LEDGER_PUT_IMPORTED_ENTRY, entry, sizeof *entry);
    return added_id();
}

uint32_t lgfx_add_noted(lgfx_store_t *store, const ledger_entry_t *entry, const char *note) {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    ledger_entry_t noted = *entry;
    uint32_t number;
    noted.note_len = (uint16_t)strlen(note);
    number = lgfx_add(store, &noted);
    if (number == 0) return 0;
    lgfx_owner_id(owner, number);
    return lgfx_send_note(store, owner, LEDGER_TEXT_ENTRY_NOTE, note) == textparts_count(lgfx_str(note)) ? number : 0;
}

uint32_t lgfx_record(lgfx_store_t *store, const ledger_count_t *count) {
    const ev_t *fact;
    uint16_t type = count->import_key != 0 ? LEDGER_PUT_IMPORTED_COUNT : LEDGER_RECORD_COUNT;
    (void)lgfx_send(store, type, count, sizeof *count);
    fact = lgfx_fact(0);
    if (fact == NULL || fact->h.type != LEDGER_COUNT_RECORDED) return 0;
    return lgfx_counted(fact).count;
}

uint32_t lgfx_record_cash(lgfx_store_t *store, int32_t night, int32_t counted_cents, bool settle) {
    ledger_count_t count = lgfx_count(night, counted_cents, settle);
    return lgfx_record(store, &count);
}

uint32_t lgfx_void(lgfx_store_t *store, uint32_t entry, uint8_t flags) {
    ledger_void_t voiding = lgfx_voiding(entry, "wrong amount");
    const ev_t *fact;
    voiding.flags = flags;
    (void)lgfx_send(store, LEDGER_VOID_ENTRY, &voiding, sizeof voiding);
    fact = lgfx_fact(0);
    if (fact == NULL || fact->h.type != LEDGER_ENTRY_VOIDED) return 0;
    return lgfx_voided(fact).number;
}

unsigned lgfx_send_note(lgfx_store_t *store, const uint8_t owner[TEXTPARTS_OWNER_BYTES], uint8_t field,
                        const char *text) {
    size_t parts = textparts_count(lgfx_str(text)), part;
    unsigned set = 0;
    for (part = 0; part < parts; part++) {
        textparts_part_t made = lgfx_part(owner, field, text, part);
        if (lgfx_send(store, LEDGER_PUT_TEXT, &made, sizeof made) == 1 && g_out[0].h.type == LEDGER_TEXT_SET) set++;
    }
    return set;
}

void lgfx_log_reset(void) {
    g_n_log = 0;
}

size_t lgfx_log_size(void) {
    return g_n_log;
}

const ev_t *lgfx_log_at(size_t slot) {
    return slot < g_n_log ? &g_log[slot] : NULL;
}

void lgfx_replay(lgfx_store_t *store) {
    size_t slot;
    lgfx_reset(store);
    for (slot = 0; slot < g_n_log; slot++) {
        ledger_fold(&store->ledger, &g_log[slot]);
        ledger_texts_fold(&store->texts, &g_log[slot]);
    }
}

rx_wiring_t lgfx_wiring(void) {
    const club_reactor_t *reactor = &ledger_module.reactors[0];
    uint16_t n_types = 0;
    size_t slot;
    uint8_t fold;
    for (slot = 0; slot < ledger_n_types && n_types < LGFX_TYPES; slot++) g_types[n_types++] = ledger_types[slot];
    for (fold = 0; fold < ledger_module.n_folds && fold < 2; fold++) {
        const club_fold_t *desc = &ledger_module.folds[fold];
        g_folds[fold] = (rx_fold_desc_t){desc->slice, desc->in, desc->n_in, desc->fn, desc->name};
    }
    g_reactors[0] = (rx_reactor_desc_t){reactor->in,       reactor->n_in,     reactor->reads, reactor->n_reads,
                                        reactor->emits,    reactor->n_emits,  reactor->max_emit,
                                        reactor->rank,     reactor->fn,       reactor->name};
    return (rx_wiring_t){g_types, n_types, g_folds, 2, g_reactors, 1, LGFX_SLICES};
}
