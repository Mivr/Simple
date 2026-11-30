#include "systems/club/money/ledger/src/ledger_internal.h"

const int32_t ledger_denomination_cents[LEDGER_DENOMINATIONS] = {
    50000, 20000, 10000, 5000, 2000, 1000, 500, 200, 100,
};

const ev_type_t ledger_types[] = {
    {LEDGER_ADD_ENTRY, LEDGER_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(ledger_entry_t), "ledger.add_entry"},
    {LEDGER_PUT_TEXT, LEDGER_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "ledger.put_text"},
    {LEDGER_VOID_ENTRY, LEDGER_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(ledger_void_t), "ledger.void_entry"},
    {LEDGER_RECORD_COUNT, LEDGER_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(ledger_count_t), "ledger.record_count"},
    {LEDGER_PUT_IMPORTED_ENTRY, LEDGER_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(ledger_entry_t),
     "ledger.put_imported_entry"},
    {LEDGER_PUT_IMPORTED_COUNT, LEDGER_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(ledger_count_t),
     "ledger.put_imported_count"},
    {LEDGER_ENTRY_ADDED, LEDGER_TYPE_VERSION, EV_DURABLE, 0, sizeof(ledger_entry_t), "ledger.entry_added"},
    {LEDGER_TEXT_SET, LEDGER_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "ledger.text_set"},
    {LEDGER_ENTRY_VOIDED, LEDGER_TYPE_VERSION, EV_DURABLE, 0, sizeof(ledger_void_t), "ledger.entry_voided"},
    {LEDGER_COUNT_RECORDED, LEDGER_TYPE_VERSION, EV_DURABLE, 0, sizeof(ledger_count_t), "ledger.count_recorded"},
    {LEDGER_REJECTED, LEDGER_TYPE_VERSION, EV_DURABLE, 0, sizeof(ledger_rejected_t), "ledger.rejected"},
};

const size_t ledger_n_types = sizeof(ledger_types) / sizeof(ledger_types[0]);

_Static_assert(sizeof(ledger_types) / sizeof(ledger_types[0]) == 11, "six commands and five facts");

const ev_type_t *ledger_row(uint16_t type) {
    size_t row;
    for (row = 0; row < ledger_n_types; row++) {
        if (ledger_types[row].id == type) return &ledger_types[row];
    }
    return NULL;
}

static const uint16_t ledger_commands[] = {
    LEDGER_ADD_ENTRY,          LEDGER_PUT_TEXT,           LEDGER_VOID_ENTRY,
    LEDGER_RECORD_COUNT,       LEDGER_PUT_IMPORTED_ENTRY, LEDGER_PUT_IMPORTED_COUNT,
};

static const uint16_t ledger_facts[] = {
    LEDGER_ENTRY_ADDED, LEDGER_TEXT_SET, LEDGER_ENTRY_VOIDED, LEDGER_COUNT_RECORDED, LEDGER_REJECTED,
};

static const uint16_t ledger_core_in[] = {
    LEDGER_ENTRY_ADDED,
    LEDGER_ENTRY_VOIDED,
    LEDGER_COUNT_RECORDED,
    LEDGER_REJECTED,
};

static const uint16_t ledger_texts_in[] = {
    LEDGER_ENTRY_ADDED,
    LEDGER_TEXT_SET,
    LEDGER_ENTRY_VOIDED,
    LEDGER_COUNT_RECORDED,
};

static const uint8_t ledger_reads[] = {LEDGER_SLICE, LEDGER_TEXTS_SLICE};

static const club_fold_t ledger_folds[] = {
    {
        .slice = LEDGER_SLICE,
        .bytes = sizeof(ledger_slice_t),
        .fn = ledger_fold,
        .in = ledger_core_in,
        .n_in = sizeof ledger_core_in / sizeof ledger_core_in[0],
        .name = "ledger.core",
    },
    {
        .slice = LEDGER_TEXTS_SLICE,
        .bytes = sizeof(ledger_texts_t),
        .fn = ledger_texts_fold,
        .in = ledger_texts_in,
        .n_in = sizeof ledger_texts_in / sizeof ledger_texts_in[0],
        .name = "ledger.texts",
    },
};

static const club_reactor_t ledger_reactors[] = {
    {
        .fn = ledger_react,
        .in = ledger_commands,
        .n_in = sizeof ledger_commands / sizeof ledger_commands[0],
        .reads = ledger_reads,
        .n_reads = sizeof ledger_reads / sizeof ledger_reads[0],
        .emits = ledger_facts,
        .n_emits = sizeof ledger_facts / sizeof ledger_facts[0],
        .max_emit = LEDGER_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "ledger",
    },
};

const club_module_t ledger_module = {
    .name = "ledger",
    .types = ledger_types,
    .n_types = sizeof(ledger_types) / sizeof(ledger_types[0]),
    .folds = ledger_folds,
    .n_folds = sizeof ledger_folds / sizeof ledger_folds[0],
    .reactors = ledger_reactors,
    .n_reactors = sizeof ledger_reactors / sizeof ledger_reactors[0],
};
