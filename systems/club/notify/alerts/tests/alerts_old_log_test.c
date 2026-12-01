#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum {
    OPENED_BYTES = 72,
    DONE_BYTES = 24,
    REJECTED_BYTES = 8,
    BITS_PER_BYTE = 8,
    OLD_KINDS = 4,
    OLD_FACTS = 6,
    AMOUNT = 41280,
    MISSING_ID = 9,
    MONTH_DECEMBER = 20788
};

typedef struct {
    uint16_t kind;
    uint32_t number;
    const char *words;
} old_kind_t;

static const old_kind_t old_kinds[OLD_KINDS] = {
    {NOTIFY_KIND_INVOICE_UNPAID, 31, "invoice unpaid"},
    {NOTIFY_KIND_CARD_GAP, NFX_NIGHT, "card income gap"},
    {NOTIFY_KIND_PAYMENT_OVERDUE, 4, "payment overdue"},
    {NOTIFY_KIND_ADAPTER_FAILING, CLUB_ADAPTER_VIVA, "adapter failing"},
};

static const char old_title[] = "Invoice 0000123 not paid";

static nfx_store_t g_live;
static nfx_store_t g_replayed;
static ev_t g_log[OLD_FACTS];

static void put_le(uint8_t *at, uint64_t value, size_t bytes) {
    size_t byte;
    for (byte = 0; byte < bytes; byte++) at[byte] = (uint8_t)(value >> (BITS_PER_BYTE * byte));
}

static ev_t old_opened(const old_kind_t *old) {
    uint8_t bytes[OPENED_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, NFX_NOW, 8);
    put_le(bytes + 8, AMOUNT, 8);
    put_le(bytes + 16, old->number, 4);
    memcpy(bytes + 32, old_title, sizeof old_title - 1);
    put_le(bytes + 64, NFX_NIGHT, 4);
    put_le(bytes + 68, old->kind, 2);
    return nfx_ev(NOTIFY_OPENED, bytes, sizeof bytes);
}

static ev_t old_done(uint32_t notification) {
    uint8_t bytes[DONE_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, notification, 4);
    put_le(bytes + 4, NFX_PERSON, 4);
    put_le(bytes + 8, (uint64_t)NFX_NOW + 3600u, 8);
    return nfx_ev(NOTIFY_DONE, bytes, sizeof bytes);
}

static ev_t old_rejected(uint32_t notification, uint16_t command, uint8_t reason) {
    uint8_t bytes[REJECTED_BYTES];
    memset(bytes, 0, sizeof bytes);
    put_le(bytes, notification, 4);
    put_le(bytes + 4, command, 2);
    bytes[6] = reason;
    return nfx_ev(NOTIFY_REJECTED, bytes, sizeof bytes);
}

static void replay_old_log(void) {
    size_t position;
    for (position = 0; position < OLD_KINDS; position++) g_log[position] = old_opened(&old_kinds[position]);
    g_log[OLD_KINDS] = old_done(2);
    g_log[OLD_KINDS + 1] = old_rejected(MISSING_ID, NOTIFY_MARK_DONE, NOTIFY_REJECT_UNKNOWN);
    memset(&g_replayed, 0, sizeof g_replayed);
    for (position = 0; position < OLD_FACTS; position++) nfx_fold(&g_replayed, &g_log[position]);
}

static bool live_history(void) {
    size_t position;
    nfx_reset(&g_live);
    for (position = 0; position < OLD_KINDS; position++) {
        if (nfx_open(&g_live, old_kinds[position].kind, old_kinds[position].number) != position + 1u) return false;
    }
    if (nfx_mark(&g_live, 2, 0) != NFX_ACCEPTED) return false;
    return nfx_mark(&g_live, MISSING_ID, 0) == NOTIFY_REJECT_UNKNOWN;
}

static void t_an_old_log_replays_into_the_slices_the_current_code_builds(ctest_t *t) {
    replay_old_log();
    CHECK(t, live_history());
    CHECK_EQ_MEM(t, &g_replayed.records, sizeof g_replayed.records, &g_live.records, sizeof g_live.records);
    CHECK_EQ_MEM(t, &g_replayed.notes, sizeof g_replayed.notes, &g_live.notes, sizeof g_live.notes);
    CHECK_EQ_U64(t, g_replayed.records.n_records, OLD_KINDS);
    CHECK_EQ_U64(t, g_replayed.records.n_open, OLD_KINDS - 1);
    CHECK_EQ_U64(t, g_replayed.records.n_rejected, 1);
    CHECK_EQ_U64(t, g_replayed.records.n_ignored, 0);
}

static void t_old_records_keep_their_ids_words_and_titles(ctest_t *t) {
    const notify_record_t *done;
    size_t position;
    replay_old_log();
    for (position = 0; position < OLD_KINDS; position++) {
        const notify_record_t *record = notify_get(&g_replayed.records, (uint32_t)position + 1u);
        uint8_t subject[CLUB_ID_BYTES];
        nfx_subject(subject, old_kinds[position].number);
        CHECK(t, record != NULL && record->kind == old_kinds[position].kind);
        CHECK(t, record != NULL && nfx_str_is(notify_kind_words(record->kind), old_kinds[position].words));
        CHECK(t, nfx_str_is(notify_title(record), old_title));
        CHECK(t, notify_raised(&g_replayed.records, old_kinds[position].kind, subject));
    }
    done = notify_get(&g_replayed.records, 2);
    CHECK(t, done != NULL && done->state == NOTIFY_STATE_DONE && done->done_by == NFX_PERSON);
}

static uint32_t raise_new(nfx_store_t *store, uint16_t kind) {
    uint8_t subject[CLUB_ID_BYTES];
    ev_t event;
    memset(subject, 0, sizeof subject);
    put_le(subject, MONTH_DECEMBER, 4);
    if (!notify_raise_make(&event, kind, 0, NFX_NOW, subject, 0, nfx_str("Month 2026-12 not closed"))) return 0;
    if (nfx_send(store, NOTIFY_RAISE, event.p.b, sizeof(notify_raise_t)) != NFX_ACCEPTED) return 0;
    return store->records.n_records;
}

static void t_after_an_old_log_new_kinds_get_next_ids_old_pairs_stay(ctest_t *t) {
    size_t position;
    replay_old_log();
    CHECK_EQ_U64(t, raise_new(&g_replayed, NOTIFY_KIND_MONTH_OPEN), OLD_KINDS + 1);
    CHECK_EQ_U64(t, raise_new(&g_replayed, NOTIFY_KIND_SCHEDULE_UNAPPROVED), OLD_KINDS + 2);
    CHECK_EQ_U64(t, raise_new(&g_replayed, NOTIFY_KIND_MONTH_OPEN), 0);
    for (position = 0; position < OLD_KINDS; position++) {
        CHECK_EQ_U64(t, nfx_open(&g_replayed, old_kinds[position].kind, old_kinds[position].number), 0);
    }
    CHECK_EQ_U64(t, g_replayed.records.n_records, OLD_KINDS + 2);
    CHECK_EQ_U64(t, g_replayed.records.n_open, OLD_KINDS + 1);
}

CTEST_SUITE("alerts_old_log",
    {"an_old_log_replays_into_the_slices_the_current_code_builds",
     t_an_old_log_replays_into_the_slices_the_current_code_builds},
    {"old_records_keep_their_ids_words_and_titles", t_old_records_keep_their_ids_words_and_titles},
    {"after_an_old_log_new_kinds_get_next_ids_old_pairs_stay",
     t_after_an_old_log_new_kinds_get_next_ids_old_pairs_stay})
