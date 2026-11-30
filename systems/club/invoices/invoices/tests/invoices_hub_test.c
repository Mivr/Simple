#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/invoices/invoices/tests/invfx.h"

enum { HUB_MEMORY = 12582912, FACTS_CAP = 256, MODULES = 6, NO_RUN = 1000 };

static const char k_reason[] = "Invoice 0000004711";

static hub_t g_live, g_replay;
static _Alignas(64) unsigned char g_live_memory[HUB_MEMORY];
static _Alignas(64) unsigned char g_replay_memory[HUB_MEMORY];
static ev_t g_facts[FACTS_CAP];
static hub_memlog_t g_log;
static const club_module_t *const g_modules[MODULES] = {&sales_module,   &cardpay_module, &alerts_module,
                                                        &payreq_module,  &ledger_module,  &invoices_module};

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
    ev_t command = invfx_ev(type, payload, bytes);
    return run_event(&command);
}

static unsigned tick(int64_t now_utc) {
    ev_t event = invfx_tick_event(now_utc);
    return run_event(&event);
}

static const invoices_slice_t *invoices(void) {
    return hub_slice(&g_live, INVOICES_SLICE);
}

static const notify_slice_t *notices(void) {
    return hub_slice(&g_live, NOTIFY_SLICE);
}

static bool send(uint32_t invoice, uint8_t field, const char *text) {
    size_t parts = textparts_count(core_str_from_cstr(text)), part;
    for (part = 0; part < parts; part++) {
        textparts_part_t piece = invfx_part(invoice, field, text, part);
        if (run(INVOICES_PUT_TEXT, &piece, sizeof piece) != 1) return false;
    }
    return true;
}

static uint32_t overdue_invoice(uint32_t seed) {
    invoices_file_t file = invfx_file(seed, INVFX_NOW_UTC - 20 * INVFX_DAY_S);
    invoices_reading_t reading;
    uint32_t made;
    if (run(INVOICES_ADD_FILE, &file, sizeof file) != 1) return 0;
    made = invoices()->n_records;
    if (!send(made, INVOICES_FIELD_PATH, invfx_path) || !send(made, INVOICES_FIELD_DRIVE_ID, invfx_drive_id)) return 0;
    reading = invfx_reading(made, invfx_today() - 25, invfx_today() - 15);
    reading.number_len = (uint8_t)strlen(invfx_number);
    reading.codes = (uint16_t)(1u << (INVOICES_FIELD_IBAN - 1u));
    if (run(INVOICES_PUT_READING, &reading, sizeof reading) != 1) return 0;
    if (!send(made, INVOICES_FIELD_NUMBER, invfx_number) || !send(made, INVOICES_FIELD_IBAN, invfx_iban)) return 0;
    return made;
}

static uint32_t request_for(uint32_t invoice) {
    payreq_request_t request;
    textparts_part_t piece;
    invoices_payment_t link;
    const payreq_slice_t *payreq = hub_slice(&g_live, PAYREQ_SLICE);
    memset(&request, 0, sizeof request);
    request.requested_by = INVFX_PERSON;
    request.requested_utc = INVFX_NOW_UTC;
    request.amount_cents = INVFX_GROSS;
    request.due_day = invfx_today() + 5;
    request.reason_len = (uint16_t)strlen(k_reason);
    request.iban_len = (uint8_t)strlen(invfx_iban);
    memcpy(request.iban, invfx_iban, strlen(invfx_iban));
    if (run(PAYREQ_REQUEST, &request, sizeof request) != 1) return 0;
    memset(&piece, 0, sizeof piece);
    if (!textparts_make(core_str_from_cstr(k_reason), 0, &piece)) return 0;
    club_id_from_u32(piece.owner, payreq->n_requests);
    piece.field = PAYREQ_FIELD_REASON;
    if (run(PAYREQ_PUT_REASON, &piece, sizeof piece) != 1) return 0;
    link = invfx_payment(invoice, INVOICES_PAID_BY_REQUEST, payreq->n_requests);
    return run(INVOICES_SET_PAYMENT, &link, sizeof link) == 1 ? payreq->n_requests : 0;
}

static bool notice_is(uint32_t notification, uint32_t invoice) {
    const notify_record_t *record = notify_get(notices(), notification);
    uint8_t subject[CLUB_ID_BYTES];
    club_id_from_u32(subject, invoice);
    return record != NULL && record->kind == NOTIFY_KIND_INVOICE_UNPAID &&
           memcmp(record->subject, subject, CLUB_ID_BYTES) == 0 && record->amount_cents == INVFX_GROSS;
}

static void t_the_modules_open_in_the_hub(ctest_t *test) {
    CHECK(test, hub_memory_bytes(g_modules, MODULES) <= HUB_MEMORY);
    CHECK_EQ_U64(test, open_hub(&g_live, g_live_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, INVOICES_SLICE), sizeof(invoices_slice_t));
    CHECK_EQ_U64(test, hub_slice_bytes(&g_live, INVOICES_TEXTS_SLICE), sizeof(invoices_texts_t));
    CHECK(test, hub_type(&g_live, INVOICES_REJECTED) != NULL);
    CHECK(test, hub_type(&g_live, NOTIFY_RAISE) != NULL);
}

static void t_commands_through_the_hub_give_one_fact_each(ctest_t *test) {
    invoices_file_t again = invfx_file(1, INVFX_NOW_UTC);
    invoices_mark_t verdict = invfx_mark(9, 4);
    CHECK(test, start());
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, g_log.n_facts, 6);
    CHECK_EQ_U64(test, run(INVOICES_ADD_FILE, &again, sizeof again), 0);
    CHECK_EQ_U64(test, run(INVOICES_MARK, &verdict, sizeof verdict), 1);
    CHECK_EQ_U64(test, g_facts[g_log.n_facts - 1u].h.type, INVOICES_REJECTED);
    CHECK_EQ_U64(test, invoices_state(invoices(), 1), INVOICES_READ);
    CHECK(test, invfx_is(invoices_iban(invoices(), 1), invfx_iban));
    CHECK(test, invfx_is(invoices_text(hub_slice(&g_live, INVOICES_TEXTS_SLICE), 1, INVOICES_FIELD_NUMBER),
                         invfx_number));
}

static void t_each_tick_opens_one_notification_and_never_twice(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, overdue_invoice(2), 2);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK_EQ_U64(test, g_facts[g_log.n_facts - 1u].h.type, NOTIFY_OPENED);
    CHECK(test, notice_is(1, 1));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 1), 1);
    CHECK(test, notice_is(2, 2));
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 2), 0);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + INVFX_DAY_S), 0);
    CHECK_EQ_U64(test, notify_count(notices()), 2);
    CHECK_EQ_U64(test, notices()->n_ignored, 0);
    CHECK_EQ_U64(test, g_log.n_signals + g_log.signals_lost, 0);
}

static void t_a_requested_payment_waits_and_a_cancelled_one_is_raised(ctest_t *test) {
    payreq_cancel_t cancel;
    uint32_t ids[2] = {0, 0};
    CHECK(test, start());
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, request_for(1), 1);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 0);
    cancel.request = 1;
    cancel.cancelled_by = INVFX_PERSON;
    cancel.cancelled_utc = INVFX_NOW_UTC + 60;
    CHECK_EQ_U64(test, run(PAYREQ_CANCEL, &cancel, sizeof cancel), 1);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC + 120), 1);
    CHECK(test, notice_is(1, 1));
    CHECK_EQ_U64(test, invoices_of_request(invoices(), 1, ids, 2), 1);
    CHECK_EQ_U64(test, ids[0], 1);
}

static void t_replaying_the_logged_facts_rebuilds_every_slice(ctest_t *test) {
    CHECK(test, start());
    CHECK_EQ_U64(test, overdue_invoice(1), 1);
    CHECK_EQ_U64(test, overdue_invoice(2), 2);
    CHECK_EQ_U64(test, request_for(2), 1);
    CHECK_EQ_U64(test, tick(INVFX_NOW_UTC), 1);
    CHECK_EQ_U64(test, open_hub(&g_replay, g_replay_memory), HUB_OK);
    CHECK_EQ_U64(test, hub_memlog_replay(&g_replay, &g_log), HUB_OK);
    CHECK_EQ_MEM(test, hub_slice(&g_replay, INVOICES_SLICE), sizeof(invoices_slice_t), invoices(),
                 sizeof(invoices_slice_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, INVOICES_TEXTS_SLICE), sizeof(invoices_texts_t),
                 hub_slice(&g_live, INVOICES_TEXTS_SLICE), sizeof(invoices_texts_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, NOTIFY_SLICE), sizeof(notify_slice_t), notices(), sizeof(notify_slice_t));
    CHECK_EQ_MEM(test, hub_slice(&g_replay, PAYREQ_SLICE), sizeof(payreq_slice_t), hub_slice(&g_live, PAYREQ_SLICE),
                 sizeof(payreq_slice_t));
}

CTEST_SUITE("invoices_hub",
    {"the_modules_open_in_the_hub", t_the_modules_open_in_the_hub},
    {"commands_through_the_hub_give_one_fact_each", t_commands_through_the_hub_give_one_fact_each},
    {"each_tick_opens_one_notification_and_never_twice", t_each_tick_opens_one_notification_and_never_twice},
    {"a_requested_payment_waits_and_a_cancelled_one_is_raised",
     t_a_requested_payment_waits_and_a_cancelled_one_is_raised},
    {"replaying_the_logged_facts_rebuilds_every_slice", t_replaying_the_logged_facts_rebuilds_every_slice})
