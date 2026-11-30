#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rx/rx.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/notify/alerts/tests/nfx.h"

enum { HUB_MEMORY = 1048576, LOG_CAP = 16, REQUEST = 4, INVOICE = 31, TICK_AT = 1796000000 };

typedef struct {
    ev_t facts[LOG_CAP];
    size_t n_facts;
    size_t batches;
    size_t signals;
} sink_log_t;

static hub_t g_live;
static hub_t g_replayed;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replayed_memory[HUB_MEMORY];
static sink_log_t g_sink;

static void raise_once(const void *const *slices, const ev_t *event, rx_emit_t *out, uint16_t kind,
                       uint32_t number) {
    club_tick_t tick;
    uint8_t subject[CLUB_ID_BYTES];
    ev_t raise;
    if (!ev_get(event, &club_root_types[0], &tick, sizeof tick)) return;
    nfx_subject(subject, number);
    if (notify_raised(slices[0], kind, subject)) return;
    if (!notify_raise_make(&raise, kind, 0, (uint32_t)tick.now_utc, subject, 1000, nfx_str("Raised on a tick"))) return;
    raise.h.mono_ms = event->h.mono_ms;
    raise.h.corr = event->h.corr;
    if (!rx_emit(out, &raise)) return;
}

static void watch_requests(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    raise_once(slices, event, out, NOTIFY_KIND_PAYMENT_OVERDUE, REQUEST);
}

static void watch_invoices(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    raise_once(slices, event, out, NOTIFY_KIND_INVOICE_UNPAID, INVOICE);
}

static const uint16_t k_tick_in[] = {CLUB_TICK};
static const uint8_t k_reads[] = {NOTIFY_SLICE};
static const uint16_t k_raise_out[] = {NOTIFY_RAISE};

static const club_reactor_t k_request_watch[] = {
    {watch_requests, k_tick_in, 1, k_reads, 1, k_raise_out, 1, 1, CLUB_RANK_DOMAIN, "test.requests_watch"},
};

static const club_reactor_t k_invoice_watch[] = {
    {watch_invoices, k_tick_in, 1, k_reads, 1, k_raise_out, 1, 1, CLUB_RANK_DOMAIN, "test.invoices_watch"},
};

static const club_module_t k_request_raiser = {"test_requests", NULL, 0, NULL, 0, k_request_watch, 1};
static const club_module_t k_invoice_raiser = {"test_invoices", NULL, 0, NULL, 0, k_invoice_watch, 1};

static bool keep_facts(void *context, const ev_t *facts, size_t count) {
    sink_log_t *log = context;
    size_t position;
    log->batches++;
    for (position = 0; position < count && log->n_facts < LOG_CAP; position++) {
        log->facts[log->n_facts++] = facts[position];
    }
    return true;
}

static void count_signal(void *context, const ev_t *signal) {
    sink_log_t *log = context;
    (void)signal;
    log->signals++;
}

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory, const club_module_t *const *modules, size_t count) {
    hub_report_t report;
    if (hub_memory_bytes(modules, count) > HUB_MEMORY) return HUB_E_MEMORY;
    return hub_open(hub, modules, count, memory, HUB_MEMORY, &report);
}

static hub_rc_t run(const ev_t *input, hub_ran_t *ran) {
    hub_out_t out = {&g_sink, keep_facts, count_signal};
    return hub_run(&g_live, input, &out, ran);
}

static hub_rc_t tick(int64_t now_utc, hub_ran_t *ran) {
    club_tick_t payload = {now_utc, 5000};
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, &club_root_types[0], &payload, sizeof payload)) return HUB_E_ARG;
    event.h.mono_ms = payload.mono_ms;
    return run(&event, ran);
}

static const notify_slice_t *live_records(void) {
    return hub_slice(&g_live, NOTIFY_SLICE);
}

static void t_the_module_validates_in_the_hub_alone(ctest_t *t) {
    const club_module_t *const modules[] = {&alerts_module};
    CHECK_EQ_U64(t, open_hub(&g_live, g_live_memory, modules, 1), HUB_OK);
    CHECK_EQ_U64(t, hub_slice_bytes(&g_live, NOTIFY_SLICE), sizeof(notify_slice_t));
    CHECK_EQ_U64(t, hub_slice_bytes(&g_live, NOTIFY_NOTES_SLICE), sizeof(notify_notes_t));
    CHECK(t, hub_type(&g_live, NOTIFY_RAISE) != NULL);
}

static void t_a_tick_with_one_raiser_opens_one_notification_and_then_nothing(ctest_t *t) {
    const club_module_t *const modules[] = {&alerts_module, &k_invoice_raiser};
    hub_ran_t ran;
    memset(&g_sink, 0, sizeof g_sink);
    CHECK_EQ_U64(t, open_hub(&g_live, g_live_memory, modules, 2), HUB_OK);
    CHECK_EQ_U64(t, tick(TICK_AT, &ran), HUB_OK);
    CHECK_EQ_U64(t, ran.facts, 1);
    CHECK_EQ_U64(t, ran.signals, 0);
    CHECK_EQ_U64(t, g_sink.signals, 0);
    CHECK_EQ_U64(t, g_sink.facts[0].h.type, NOTIFY_OPENED);
    CHECK_EQ_U64(t, g_sink.facts[0].h.mono_ms, 5000);
    CHECK_EQ_U64(t, notify_count(live_records()), 1);
    CHECK_EQ_I64(t, notify_get(live_records(), 1)->raised_utc, TICK_AT);
    CHECK_EQ_U64(t, tick(TICK_AT + 1, &ran), HUB_OK);
    CHECK_EQ_U64(t, ran.facts, 0);
    CHECK_EQ_U64(t, ran.signals, 0);
    CHECK_EQ_U64(t, g_sink.n_facts, 1);
}

static bool holds_pair(const notify_record_t *record, uint16_t kind, uint32_t number) {
    uint8_t subject[CLUB_ID_BYTES];
    nfx_subject(subject, number);
    return record != NULL && record->kind == kind && memcmp(record->subject, subject, CLUB_ID_BYTES) == 0;
}

static bool two_raisers_tick(void) {
    const club_module_t *const modules[] = {&alerts_module, &k_request_raiser, &k_invoice_raiser};
    hub_ran_t ran;
    memset(&g_sink, 0, sizeof g_sink);
    if (open_hub(&g_live, g_live_memory, modules, 3) != HUB_OK) return false;
    if (open_hub(&g_replayed, g_replayed_memory, modules, 3) != HUB_OK) return false;
    return tick(TICK_AT, &ran) == HUB_OK && ran.facts == 2 && ran.signals == 0;
}

static void t_two_raises_on_one_tick_get_ids_one_and_two_in_one_batch(ctest_t *t) {
    hub_ran_t ran;
    CHECK(t, two_raisers_tick());
    CHECK_EQ_U64(t, g_sink.batches, 1);
    CHECK_EQ_U64(t, g_sink.n_facts, 2);
    CHECK_EQ_U64(t, g_sink.facts[0].h.type, NOTIFY_OPENED);
    CHECK_EQ_U64(t, g_sink.facts[1].h.type, NOTIFY_OPENED);
    CHECK_EQ_U64(t, notify_count(live_records()), 2);
    CHECK_EQ_U64(t, live_records()->n_ignored, 0);
    CHECK(t, holds_pair(notify_get(live_records(), 1), NOTIFY_KIND_PAYMENT_OVERDUE, REQUEST));
    CHECK(t, holds_pair(notify_get(live_records(), 2), NOTIFY_KIND_INVOICE_UNPAID, INVOICE));
    CHECK_EQ_U64(t, tick(TICK_AT + 1, &ran), HUB_OK);
    CHECK_EQ_U64(t, ran.facts, 0);
    CHECK_EQ_U64(t, g_sink.batches, 1);
}

static void t_replaying_the_logged_facts_gives_the_same_slices_ids_included(ctest_t *t) {
    size_t position;
    CHECK(t, two_raisers_tick());
    for (position = 0; position < g_sink.n_facts; position++) {
        CHECK_EQ_U64(t, hub_replay(&g_replayed, &g_sink.facts[position]), HUB_OK);
    }
    CHECK_EQ_MEM(t, hub_slice(&g_replayed, NOTIFY_SLICE), sizeof(notify_slice_t), live_records(),
                 sizeof(notify_slice_t));
    CHECK_EQ_MEM(t, hub_slice(&g_replayed, NOTIFY_NOTES_SLICE), sizeof(notify_notes_t),
                 hub_slice(&g_live, NOTIFY_NOTES_SLICE), sizeof(notify_notes_t));
}

static void t_marking_id_two_done_marks_the_second_pair(ctest_t *t) {
    notify_done_t done = nfx_done(2, 0);
    ev_t command = nfx_ev(NOTIFY_MARK_DONE, &done, sizeof done);
    hub_ran_t ran;
    CHECK(t, two_raisers_tick());
    CHECK_EQ_U64(t, run(&command, &ran), HUB_OK);
    CHECK_EQ_U64(t, ran.facts, 1);
    CHECK_EQ_U64(t, g_sink.facts[2].h.type, NOTIFY_DONE);
    CHECK_EQ_U64(t, notify_get(live_records(), 2)->state, NOTIFY_STATE_DONE);
    CHECK_EQ_U64(t, notify_get(live_records(), 1)->state, NOTIFY_STATE_OPEN);
    CHECK_EQ_U64(t, notify_open_count(live_records()), 1);
    CHECK_EQ_U64(t, run(&command, &ran), HUB_OK);
    CHECK_EQ_U64(t, ran.facts, 0);
}

CTEST_SUITE("alerts_hub",
    {"the_module_validates_in_the_hub_alone", t_the_module_validates_in_the_hub_alone},
    {"a_tick_with_one_raiser_opens_one_notification_and_then_nothing",
     t_a_tick_with_one_raiser_opens_one_notification_and_then_nothing},
    {"two_raises_on_one_tick_get_ids_one_and_two_in_one_batch",
     t_two_raises_on_one_tick_get_ids_one_and_two_in_one_batch},
    {"replaying_the_logged_facts_gives_the_same_slices_ids_included",
     t_replaying_the_logged_facts_gives_the_same_slices_ids_included},
    {"marking_id_two_done_marks_the_second_pair", t_marking_id_two_done_marks_the_second_pair})
