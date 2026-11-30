#include "systems/club/invoices/invoices/src/invoices_internal.h"

const ev_type_t invoices_types[] = {
    {INVOICES_ADD_FILE, INVOICES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(invoices_file_t), "invoices.add_file"},
    {INVOICES_PUT_READING, INVOICES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(invoices_reading_t), "invoices.put_reading"},
    {INVOICES_CORRECT, INVOICES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(invoices_reading_t), "invoices.correct"},
    {INVOICES_PUT_TEXT, INVOICES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(textparts_part_t), "invoices.put_text"},
    {INVOICES_MARK, INVOICES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(invoices_mark_t), "invoices.mark"},
    {INVOICES_SET_PAYMENT, INVOICES_TYPE_VERSION, EV_EPHEMERAL, 0, sizeof(invoices_payment_t), "invoices.set_payment"},
    {INVOICES_FILE_ADDED, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(invoices_file_t), "invoices.file_added"},
    {INVOICES_READING_SET, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(invoices_reading_t), "invoices.reading_set"},
    {INVOICES_CORRECTED, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(invoices_reading_t), "invoices.corrected"},
    {INVOICES_TEXT_SET, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(textparts_part_t), "invoices.text_set"},
    {INVOICES_MARKED, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(invoices_mark_t), "invoices.marked"},
    {INVOICES_PAYMENT_SET, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(invoices_payment_t), "invoices.payment_set"},
    {INVOICES_REJECTED, INVOICES_TYPE_VERSION, EV_DURABLE, 0, sizeof(invoices_rejected_t), "invoices.rejected"},
};

const size_t invoices_n_types = sizeof(invoices_types) / sizeof(invoices_types[0]);

_Static_assert(sizeof(invoices_types) / sizeof(invoices_types[0]) == 13, "six commands and seven facts");
_Static_assert((int)INVOICES_REQUEST_UNKNOWN == (int)PAYREQ_UNKNOWN, "request status follows payreq_status_t");
_Static_assert((int)INVOICES_REQUEST_REQUESTED == (int)PAYREQ_REQUESTED, "request status follows payreq_status_t");
_Static_assert((int)INVOICES_REQUEST_PAID == (int)PAYREQ_PAID, "request status follows payreq_status_t");
_Static_assert((int)INVOICES_REQUEST_CANCELLED == (int)PAYREQ_CANCELLED, "request status follows payreq_status_t");
_Static_assert(NOTIFY_KIND_INVOICE_UNPAID == CLUB_BASE_INVOICES + 0x01, "the unpaid kind is in the invoices range");

static const uint16_t invoices_commands[] = {
    INVOICES_ADD_FILE, INVOICES_PUT_READING, INVOICES_CORRECT, INVOICES_PUT_TEXT, INVOICES_MARK, INVOICES_SET_PAYMENT,
};

static const uint16_t invoices_facts[] = {
    INVOICES_FILE_ADDED, INVOICES_READING_SET, INVOICES_CORRECTED, INVOICES_TEXT_SET,
    INVOICES_MARKED,     INVOICES_PAYMENT_SET, INVOICES_REJECTED,
};

static const uint16_t invoices_core_in[] = {
    INVOICES_FILE_ADDED, INVOICES_READING_SET, INVOICES_CORRECTED, INVOICES_TEXT_SET,
    INVOICES_MARKED,     INVOICES_PAYMENT_SET, INVOICES_REJECTED,
};

static const uint16_t invoices_texts_in[] = {
    INVOICES_FILE_ADDED, INVOICES_READING_SET, INVOICES_CORRECTED,
    INVOICES_TEXT_SET,   INVOICES_MARKED,      INVOICES_PAYMENT_SET,
};

static const uint8_t invoices_reads[] = {
    INVOICES_SLICE, INVOICES_TEXTS_SLICE, LEDGER_SLICE, NOTIFY_SLICE, PAYREQ_SLICE,
};

_Static_assert(sizeof invoices_reads == INVOICES_READ_SLICES, "both reactors read the five slices of the view");

static const uint16_t invoices_tick_in[] = {CLUB_TICK};

static const uint16_t invoices_tick_emits[] = {NOTIFY_RAISE};

static const club_fold_t invoices_folds[] = {
    {
        .slice = INVOICES_SLICE,
        .bytes = sizeof(invoices_slice_t),
        .fn = invoices_fold,
        .in = invoices_core_in,
        .n_in = sizeof invoices_core_in / sizeof invoices_core_in[0],
        .name = "invoices.core",
    },
    {
        .slice = INVOICES_TEXTS_SLICE,
        .bytes = sizeof(invoices_texts_t),
        .fn = invoices_texts_fold,
        .in = invoices_texts_in,
        .n_in = sizeof invoices_texts_in / sizeof invoices_texts_in[0],
        .name = "invoices.texts",
    },
};

static const club_reactor_t invoices_reactors[] = {
    {
        .fn = invoices_react,
        .in = invoices_commands,
        .n_in = sizeof invoices_commands / sizeof invoices_commands[0],
        .reads = invoices_reads,
        .n_reads = sizeof invoices_reads / sizeof invoices_reads[0],
        .emits = invoices_facts,
        .n_emits = sizeof invoices_facts / sizeof invoices_facts[0],
        .max_emit = INVOICES_MAX_EMIT,
        .rank = CLUB_RANK_DOMAIN,
        .name = "invoices",
    },
    {
        .fn = invoices_tick,
        .in = invoices_tick_in,
        .n_in = sizeof invoices_tick_in / sizeof invoices_tick_in[0],
        .reads = invoices_reads,
        .n_reads = sizeof invoices_reads / sizeof invoices_reads[0],
        .emits = invoices_tick_emits,
        .n_emits = sizeof invoices_tick_emits / sizeof invoices_tick_emits[0],
        .max_emit = INVOICES_RAISE_PER_TICK,
        .rank = CLUB_RANK_DOMAIN,
        .name = "invoices.unpaid",
    },
};

const club_module_t invoices_module = {
    .name = "invoices",
    .types = invoices_types,
    .n_types = sizeof(invoices_types) / sizeof(invoices_types[0]),
    .folds = invoices_folds,
    .n_folds = sizeof invoices_folds / sizeof invoices_folds[0],
    .reactors = invoices_reactors,
    .n_reactors = sizeof invoices_reactors / sizeof invoices_reactors[0],
};
