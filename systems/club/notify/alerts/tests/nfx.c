#include "systems/club/notify/alerts/tests/nfx.h"

#include <string.h>

enum { NFX_CYRILLIC_MAX = 200, NFX_LETTER_BYTES = 2 };

static ev_t g_last;
static ev_t g_facts[NFX_FACTS_CAP];
static ev_t *g_log;
static size_t g_log_cap;
static size_t *g_log_count;
static char g_cyrillic[2][NFX_CYRILLIC_MAX * NFX_LETTER_BYTES + 1];
static unsigned g_cyrillic_turn;

static const ev_type_t *row_of(uint16_t type) {
    size_t position;
    for (position = 0; position < notify_n_types; position++) {
        if (notify_types[position].id == type) return &notify_types[position];
    }
    return NULL;
}

void nfx_reset(nfx_store_t *store) {
    memset(store, 0, sizeof *store);
    memset(&g_last, 0, sizeof g_last);
    g_log = NULL;
    g_log_cap = 0;
    g_log_count = NULL;
}

ev_t nfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, row_of(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    return event;
}

void nfx_subject(uint8_t subject[CLUB_ID_BYTES], uint32_t number) {
    club_id_from_u32(subject, number);
}

notify_raise_t nfx_raise(uint16_t kind, uint32_t number) {
    notify_raise_t raise;
    memset(&raise, 0, sizeof raise);
    raise.kind = kind;
    raise.subsystem = (uint8_t)(kind >> 8);
    raise.night = NFX_NIGHT;
    raise.raised_utc = NFX_NOW;
    nfx_subject(raise.subject, number);
    raise.amount_cents = 41280;
    memcpy(raise.title, "Invoice 0000123 not paid", 24);
    return raise;
}

notify_done_t nfx_done(uint32_t notification, uint16_t note_len) {
    notify_done_t done;
    memset(&done, 0, sizeof done);
    done.id = notification;
    done.person = NFX_PERSON;
    done.done_utc = NFX_NOW + 3600;
    done.note_len = note_len;
    return done;
}

textparts_part_t nfx_part(uint32_t notification, const char *text, size_t part) {
    textparts_part_t made;
    memset(&made, 0, sizeof made);
    if (!textparts_make(nfx_str(text), part, &made)) memset(&made, 0xEE, sizeof made);
    club_id_from_u32(made.owner, notification);
    made.field = NOTIFY_FIELD_NOTE;
    return made;
}

unsigned nfx_react(const nfx_store_t *store, const ev_t *input) {
    const void *slices[2] = {&store->records, &store->notes};
    rx_emit_t out = {g_facts, 0, NFX_FACTS_CAP};
    memset(g_facts, 0, sizeof g_facts);
    alerts_module.reactors[0].fn(slices, input, &out);
    return out.n;
}

const ev_t *nfx_fact(unsigned position) {
    return &g_facts[position % NFX_FACTS_CAP];
}

static bool fold_takes(const club_fold_t *fold, uint16_t type) {
    uint8_t position;
    for (position = 0; position < fold->n_in; position++) {
        if (fold->in[position] == type) return true;
    }
    return false;
}

void nfx_fold(nfx_store_t *store, const ev_t *fact) {
    uint8_t position;
    for (position = 0; position < alerts_module.n_folds; position++) {
        const club_fold_t *fold = &alerts_module.folds[position];
        void *slice = fold->slice == NOTIFY_SLICE ? (void *)&store->records : (void *)&store->notes;
        if (fold_takes(fold, fact->h.type)) fold->fn(slice, fact);
    }
}

void nfx_record_into(ev_t *log, size_t cap, size_t *count) {
    g_log = log;
    g_log_cap = cap;
    g_log_count = count;
    *count = 0;
}

static void keep(const ev_t *fact) {
    g_last = *fact;
    if (g_log != NULL && *g_log_count < g_log_cap) g_log[(*g_log_count)++] = *fact;
}

uint8_t nfx_send(nfx_store_t *store, uint16_t type, const void *payload, size_t bytes) {
    ev_t input = nfx_ev(type, payload, bytes);
    unsigned count = nfx_react(store, &input);
    unsigned position;
    if (count == 0) return NFX_NO_FACT;
    for (position = 0; position < count && position < NFX_FACTS_CAP; position++) {
        nfx_fold(store, nfx_fact(position));
        keep(nfx_fact(position));
    }
    if (nfx_fact(0)->h.type != NOTIFY_REJECTED) return NFX_ACCEPTED;
    return nfx_rejected(nfx_fact(0)).reason;
}

const ev_t *nfx_last(void) {
    return &g_last;
}

notify_rejected_t nfx_rejected(const ev_t *fact) {
    notify_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    if (!ev_get(fact, row_of(NOTIFY_REJECTED), &rejected, sizeof rejected)) rejected.reason = NFX_NO_FACT;
    return rejected;
}

uint32_t nfx_open(nfx_store_t *store, uint16_t kind, uint32_t number) {
    notify_raise_t raise = nfx_raise(kind, number);
    uint32_t before = store->records.n_records;
    if (nfx_send(store, NOTIFY_RAISE, &raise, sizeof raise) != NFX_ACCEPTED) return 0;
    return store->records.n_records == before + 1u ? store->records.n_records : 0;
}

uint8_t nfx_mark(nfx_store_t *store, uint32_t notification, uint16_t note_len) {
    notify_done_t done = nfx_done(notification, note_len);
    return nfx_send(store, NOTIFY_MARK_DONE, &done, sizeof done);
}

uint8_t nfx_put(nfx_store_t *store, uint32_t notification, const char *text, size_t part) {
    textparts_part_t made = nfx_part(notification, text, part);
    return nfx_send(store, NOTIFY_PUT_NOTE, &made, sizeof made);
}

bool nfx_close(nfx_store_t *store, uint32_t notification, const char *note) {
    size_t parts = textparts_count(nfx_str(note));
    size_t part;
    if (nfx_mark(store, notification, (uint16_t)strlen(note)) != NFX_ACCEPTED) return false;
    for (part = 0; part < parts; part++) {
        if (nfx_put(store, notification, note, part) != NFX_ACCEPTED) return false;
    }
    return true;
}

core_str_t nfx_str(const char *text) {
    return (core_str_t){text, strlen(text)};
}

bool nfx_str_is(core_str_t text, const char *expected) {
    return text.len == strlen(expected) && (text.len == 0 || memcmp(text.ptr, expected, text.len) == 0);
}

const char *nfx_cyrillic(size_t letters) {
    char *buffer = g_cyrillic[g_cyrillic_turn++ % 2u];
    size_t position;
    if (letters > NFX_CYRILLIC_MAX) letters = NFX_CYRILLIC_MAX;
    for (position = 0; position < letters; position++) {
        memcpy(buffer + position * NFX_LETTER_BYTES, "Ж", NFX_LETTER_BYTES);
    }
    buffer[letters * NFX_LETTER_BYTES] = 0;
    return buffer;
}
