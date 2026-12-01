#include "systems/club/books/monthcheck/monthcheck.h"

#include "systems/club/notify/alerts/alerts.h"

static const uint16_t monthcheck_watch_in[] = {CLUB_TICK};

static const uint16_t monthcheck_watch_emits[] = {NOTIFY_RAISE};

static const uint8_t monthcheck_reads[] = {
    MONTHEND_SLICE,
    BANKBOOK_SLICE,
    RECON_SLICE,
    FISCAL_SLICE,
    LEDGER_SLICE,
    INVOICES_SLICE,
    INVOICES_TEXTS_SLICE,
    SALES_SLICE,
    SHIFTS_SLICE,
    CLUB_SLICE_CALENDAR,
    NOTIFY_SLICE,
};

_Static_assert(sizeof monthcheck_reads == MONTHCHECK_READ_SLICES, "the watch reads the inputs and the notify slice");

static const club_reactor_t monthcheck_reactors[] = {
    {
        .fn = monthcheck_watch,
        .in = monthcheck_watch_in,
        .n_in = sizeof monthcheck_watch_in / sizeof monthcheck_watch_in[0],
        .reads = monthcheck_reads,
        .n_reads = sizeof monthcheck_reads / sizeof monthcheck_reads[0],
        .emits = monthcheck_watch_emits,
        .n_emits = sizeof monthcheck_watch_emits / sizeof monthcheck_watch_emits[0],
        .max_emit = MONTHCHECK_RAISE_PER_TICK,
        .rank = CLUB_RANK_DOMAIN,
        .name = "monthcheck.watch",
    },
};

const club_module_t monthcheck_module = {
    .name = "monthcheck",
    .types = NULL,
    .n_types = 0,
    .folds = NULL,
    .n_folds = 0,
    .reactors = monthcheck_reactors,
    .n_reactors = sizeof monthcheck_reactors / sizeof monthcheck_reactors[0],
};
