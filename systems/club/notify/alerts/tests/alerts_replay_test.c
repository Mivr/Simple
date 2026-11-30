#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { LOG_CAP = 64 };

static nfx_store_t g_live;
static nfx_store_t g_replayed;
static nfx_store_t g_once;
static ev_t g_log[LOG_CAP];
static size_t g_logged;

static bool mixed_history(void) {
    const char *note = nfx_cyrillic(40);
    nfx_reset(&g_live);
    nfx_record_into(g_log, LOG_CAP, &g_logged);
    if (nfx_open(&g_live, NOTIFY_KIND_INVOICE_UNPAID, 31) != 1) return false;
    if (nfx_open(&g_live, NOTIFY_KIND_CARD_GAP, NFX_NIGHT) != 2) return false;
    if (nfx_open(&g_live, NOTIFY_KIND_PAYMENT_OVERDUE, 4) != 3) return false;
    if (nfx_open(&g_live, NOTIFY_KIND_ADAPTER_FAILING, CLUB_ADAPTER_VIVA) != 4) return false;
    if (!nfx_close(&g_live, 2, note) || !nfx_close(&g_live, 3, "paid in the app")) return false;
    if (nfx_mark(&g_live, 4, 0) != NFX_ACCEPTED || nfx_mark(&g_live, 9, 0) != NOTIFY_REJECT_UNKNOWN) return false;
    if (nfx_mark(&g_live, 1, 12) != NFX_ACCEPTED) return false;
    if (nfx_put(&g_live, 1, "half of it", 0) != NOTIFY_REJECT_NOTE_LENGTH) return false;
    return nfx_put(&g_live, 1, "half of note", 0) == NFX_ACCEPTED;
}

static void replay(void) {
    size_t position;
    memset(&g_replayed, 0, sizeof g_replayed);
    for (position = 0; position < g_logged; position++) nfx_fold(&g_replayed, &g_log[position]);
}

static void t_replaying_every_fact_into_zeroed_slices_gives_the_same_bytes(ctest_t *t) {
    CHECK(t, mixed_history());
    CHECK_EQ_U64(t, g_logged, 14);
    replay();
    CHECK_EQ_MEM(t, &g_replayed.records, sizeof g_replayed.records, &g_live.records, sizeof g_live.records);
    CHECK_EQ_MEM(t, &g_replayed.notes, sizeof g_replayed.notes, &g_live.notes, sizeof g_live.notes);
    CHECK_EQ_U64(t, g_replayed.records.n_rejected, 2);
    CHECK_EQ_U64(t, g_replayed.records.n_open, 0);
    CHECK_EQ_U64(t, g_replayed.records.n_ignored, 0);
    CHECK(t, nfx_str_is(notify_note(&g_replayed.notes, 1), "half of note"));
    CHECK(t, nfx_str_is(notify_note(&g_replayed.notes, 3), "paid in the app"));
}

static void t_replaying_the_log_twice_keeps_records_index_and_notes(ctest_t *t) {
    size_t position;
    CHECK(t, mixed_history());
    replay();
    g_once = g_replayed;
    for (position = 0; position < g_logged; position++) nfx_fold(&g_replayed, &g_log[position]);
    CHECK_EQ_MEM(t, g_replayed.records.records, sizeof g_once.records.records, g_once.records.records,
                 sizeof g_once.records.records);
    CHECK_EQ_MEM(t, g_replayed.records.index, sizeof g_once.records.index, g_once.records.index,
                 sizeof g_once.records.index);
    CHECK_EQ_MEM(t, g_replayed.notes.pool, sizeof g_once.notes.pool, g_once.notes.pool, sizeof g_once.notes.pool);
    CHECK_EQ_MEM(t, g_replayed.notes.refs, sizeof g_once.notes.refs, g_once.notes.refs, sizeof g_once.notes.refs);
    CHECK_EQ_U64(t, g_replayed.records.n_records, 4);
    CHECK_EQ_U64(t, g_replayed.records.n_open, 0);
    CHECK_EQ_U64(t, g_replayed.notes.used, g_once.notes.used);
}

CTEST_SUITE("alerts_replay",
    {"replaying_every_fact_into_zeroed_slices_gives_the_same_bytes",
     t_replaying_every_fact_into_zeroed_slices_gives_the_same_bytes},
    {"replaying_the_log_twice_keeps_records_index_and_notes",
     t_replaying_the_log_twice_keeps_records_index_and_notes})
