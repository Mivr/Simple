#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/bank/payreq/tests/prfx.h"

enum {
    HUB_MEMORY = 4194304,
    FACTS_CAP = 64,
    MODULES = 4,
    AMOUNT = 52000,
    GAP = 700,
    WATCH_AT = PRFX_NOW_UTC + 2 * PRFX_DAY_S,
    NO_RUN = 1000
};

static const char k_reason[] = "Stage lights repair";

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static const club_module_t *const g_modules[MODULES] = {&sales_module, &cardpay_module, &alerts_module,
                                                        &payreq_module};

static hub_rc_t open_hub(hub_t *hub, unsigned char *memory) {
    hub_report_t report;
    return hub_open(hub, g_modules, MODULES, memory, HUB_MEMORY, &report);
}

static bool start(void) {
    memset(&g_log, 0, sizeof g_log);
    g_log.facts = g_facts;
    g_log.facts_cap = FACTS_CAP;
    return open_hub(&g_live, g_live_memory) == HUB_OK;
}

static unsigned run_event(const ev_t *input) {
    hub_out_t out = hub_memlog_out(&g_log);
    hub_ran_t ran;
    if (hub_run(&g_live, input, &out, &ran) != HUB_OK) return NO_RUN;
    return ran.facts;
}

static unsigned run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command = prfx_ev(type, payload, bytes);
    return run_event(&command);
}

static unsigned tick(int64_t now_utc) {
    ev_t event = prfx_tick(now_utc);
    return run_event(&event);
}

static uint32_t open_request(void) {
    payreq_request_t request = prfx_request(AMOUNT, prfx_today(), (uint16_t)strlen(k_reason), prfx_iban_bg);
    textparts_part_t piece;
    const payreq_slice_t *slice = hub_slice(&g_live, PAYREQ_SLICE);
    if (run(PAYREQ_REQUEST, &request, sizeof request) != 1) return 0;
    piece = prfx_part(slice->n_requests, k_reason, 0);
    if (run(PAYREQ_PUT_REASON, &piece, sizeof piece) != 1) return 0;
    return slice->n_requests;
}

static unsigned open_gap(int32_t night) {
    cardpay_sale_t sale;
    cardpay_taken_up_to_t viva = {prfx_night_start(night + 2)};
    sales_taken_up_to_t fiscal = {prfx_night_start(night + 2)};
    memset(&sale, 0, sizeof sale);
    club_id_from_u32(sale.sale_id, 501);
    sale.ins_utc = prfx_night_start(night) + 40000;
    sale.night = night;
    sale.amount_cents = GAP;
    sale.terminal = 16001;
    sale.status = CARDPAY_STATUS_FINISHED;
    sale.type = CARDPAY_TYPE_CHARGE;
    sale.flags = CARDPAY_FLAG_TILL;
    return run(CARDPAY_PUT_SALE, &sale, sizeof sale) + run(CARDPAY_PUT_TAKEN_UP_TO, &viva, sizeof viva) +
           run(SALES_PUT_TAKEN_UP_TO, &fiscal, sizeof fiscal);
}

static const notify_slice_t *notices(void) {
    return hub_slice(&g_live, NOTIFY_SLICE);
}

static bool notice_is(uint32_t notification, uint16_t kind, uint32_t number) {
    const notify_record_t *record = notify_get(notices(), notification);
    uint8_t subject[CLUB_ID_BYTES];
    club_id_from_u32(subject, number);
    return record != NULL && record->kind == kind && memcmp(record->subject, subject, CLUB_ID_BYTES) == 0 &&
           record->raised_utc >= WATCH_AT;
}

static bool two_overdue_and_a_gap(void) {
    int32_t night = prfx_tonight(WATCH_AT) - 2;
    return start() && open_request() == 1 && open_request() == 2 && open_gap(night) == 3;
}

static void t_the_modules_open_in_the_hub(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, MODULES) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, PAYREQ_SLICE), sizeof(payreq_slice_t));
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, PAYREQ_TEXTS_SLICE), sizeof(payreq_texts_t));
    CHECK(test, hub_type(&g_live, PAYREQ_REJECTED) != NULL);
    CHECK(test, hub_type(&g_live, NOTIFY_RAISE) != NULL);
}

static void t_commands_through_the_hub_give_one_fact_each(ctest_t *test) {
    payreq_request_t bad = prfx_request(0, prfx_today(), 4, prfx_iban_bg);
    payreq_paid_t paid = prfx_paid(1, prfx_today());
    int32_t paid_day = 0;
    CHECK(test, start());
    CHECK_EQ_U64(test, open_request(), 1);
    CHECK_EQ_U64(test, run(PAYREQ_REQUEST, &bad, sizeof bad), 1);
    CHECK_EQ_U64(test, g_facts[2].h.type, PAYREQ_REJECTED);
    CHECK_EQ_U64(test, run(PAYREQ_MARK_PAID, &paid, sizeof paid), 1);
    CHECK_EQ_U64(test, run(PAYREQ_MARK_PAID, &paid, sizeof paid), 1);
    CHECK_EQ_U64(test, g_log.n_facts, 5);
    CHECK_EQ_U64(test, payreq_status(hub_slice(&g_live, PAYREQ_SLICE), 1, &paid_day), PAYREQ_PAID);
    CHECK_EQ_I64(test, paid_day, prfx_today());
    CHECK(test, prfx_is(payreq_reason(hub_slice(&g_live, PAYREQ_TEXTS_SLICE), 1), k_reason));
}

static void t_each_tick_opens_one_notification_and_never_a_pair_twice(ctest_t *test) {
    int32_t night = prfx_tonight(WATCH_AT) - 2;
    CHECK(test, two_overdue_and_a_gap());
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    CHECK_EQ_U64(test, g_facts[g_log.n_facts - 1].h.type, NOTIFY_OPENED);
    CHECK(test, notice_is(1, NOTIFY_KIND_PAYMENT_OVERDUE, 1));
    CHECK_EQ_U64(test, tick(WATCH_AT + 1), 1);
    CHECK(test, notice_is(2, NOTIFY_KIND_PAYMENT_OVERDUE, 2));
    CHECK_EQ_U64(test, tick(WATCH_AT + 2), 1);
    CHECK(test, notice_is(3, NOTIFY_KIND_CARD_GAP, (uint32_t)night));
    CHECK_EQ_I64(test, notify_get(notices(), 3)->amount_cents, GAP);
    CHECK_EQ_I64(test, notify_get(notices(), 3)->night, night);
    CHECK_EQ_U64(test, tick(WATCH_AT + 3), 0);
    CHECK_EQ_U64(test, tick(WATCH_AT + PRFX_DAY_S), 0);
    CHECK_EQ_U64(test, notify_count(notices()), 3);
    CHECK_EQ_U64(test, notices()->n_ignored, 0);
    CHECK_EQ_U64(test, g_log.n_signals + g_log.signals_lost, 0);
}

static void t_a_notification_marked_done_is_not_raised_again(ctest_t *test) {
    notify_done_t done;
    CHECK(test, two_overdue_and_a_gap());
    CHECK_EQ_U64(test, tick(WATCH_AT), 1);
    memset(&done, 0, sizeof done);
    done.id = 1;
    done.person = PRFX_PERSON;
    done.done_utc = WATCH_AT + 5;
    CHECK_EQ_U64(test, run(NOTIFY_MARK_DONE, &done, sizeof done), 1);
    CHECK_EQ_U64(test, tick(WATCH_AT + 10), 1);
    CHECK(test, notice_is(2, NOTIFY_KIND_PAYMENT_OVERDUE, 2));
    CHECK_EQ_U64(test, tick(WATCH_AT + 11), 1);
    CHECK_EQ_U64(test, tick(WATCH_AT + 12), 0);
    CHECK_EQ_U64(test, notify_count(notices()), 3);
}

static void t_replaying_the_logged_facts_rebuilds_every_slice(ctest_t *test) {
    CHECK(test, two_overdue_and_a_gap());
    CHECK_EQ_U64(test, tick(WATCH_AT) + tick(WATCH_AT + 1) + tick(WATCH_AT + 2), 3);
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, hub_slice(&g_replay, PAYREQ_SLICE), sizeof(payreq_slice_t), hub_slice(&g_live, PAYREQ_SLICE),
                 sizeof(payreq_slice_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, PAYREQ_TEXTS_SLICE), sizeof(payreq_texts_t),
                 hub_slice(&g_live, PAYREQ_TEXTS_SLICE), sizeof(payreq_texts_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, NOTIFY_SLICE), sizeof(notify_slice_t), notices(), sizeof(notify_slice_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, CARDPAY_SLICE), sizeof(cardpay_slice_t), hub_slice(&g_live, CARDPAY_SLICE),
                 sizeof(cardpay_slice_t));
}

CTEST_SUITE("payreq_hub",
    {"the_modules_open_in_the_hub", t_the_modules_open_in_the_hub},
    {"commands_through_the_hub_give_one_fact_each", t_commands_through_the_hub_give_one_fact_each},
    {"each_tick_opens_one_notification_and_never_a_pair_twice",
     t_each_tick_opens_one_notification_and_never_a_pair_twice},
    {"a_notification_marked_done_is_not_raised_again", t_a_notification_marked_done_is_not_raised_again},
    {"replaying_the_logged_facts_rebuilds_every_slice", t_replaying_the_logged_facts_rebuilds_every_slice})
