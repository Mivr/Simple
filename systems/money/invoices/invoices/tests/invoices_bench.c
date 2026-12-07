#include "systems/money/invoices/invoices/tests/invoices_bench.h"

#include <string.h>

#include "systems/money/invoices/invoices/tests/invoices_direct.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 16777216 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static money_invoices_state invoices_state;
static money_ledger_shared_state ledger_state;
static money_bank_state bank_state;
static money_invoices_state invoices_image;
static money_ledger_shared_state ledger_image;
static money_bank_state bank_image;
static evtest_kit kit;
static direct_sink sink;
static bool direct_mode;
static int64_t request_time_us;
static bool images_dirty = true;
static uint64_t last_cause;

static const ev_instance instances[] = {{.module = &invoices_module}};

static const ev_selector ledger_selectors[] = {
    {.name = "money.ledger_shared", .offset = 0, .bytes = sizeof(money_ledger_shared_ledger)},
};

static const ev_module ledger_module = {.name = "money.ledger_shared", .selectors = ledger_selectors, .selector_count = 1,
                                        .state_bytes = sizeof(money_ledger_shared_state)};

static const ev_selector bank_selectors[] = {
    {.name = "money.bank", .offset = 0, .bytes = sizeof(money_bank_bank)},
};

static const ev_module bank_module = {.name = "money.bank", .selectors = bank_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(money_bank_state)};

static const ev_instance shared[] = {
    {.module = &money_invoices_module, .state = &invoices_state, .state_bytes = sizeof invoices_state},
    {.module = &ledger_module, .state = &ledger_state, .state_bytes = sizeof ledger_state},
    {.module = &bank_module, .state = &bank_state, .state_bytes = sizeof bank_state},
};

static const ev_subsystem subsystem = {.name = "invoices", .catalog = &invoices_catalog, .instances = instances,
                                       .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {INVOICES_SUBMIT_FILE, &invoices_submit_file_entry},     {INVOICES_SUBMIT_READING, &invoices_submit_reading_entry},
    {INVOICES_CORRECT, &invoices_correct_entry},             {INVOICES_LINK_PAYMENT, &invoices_link_payment_entry},
    {INVOICES_UNLINK_PAYMENT, &invoices_unlink_payment_entry}, {INVOICES_MARK_NOT_INVOICE, &invoices_mark_not_invoice_entry},
    {INVOICES_SET_PAYMENT, &invoices_set_payment_entry},
};

static void bench_reset(bool direct) {
    direct_mode = direct;
    request_time_us = invoices_bench_time_of(BENCH_DAY);
    memset(&sink, 0, sizeof sink);
    if (images_dirty) {
        memset(&invoices_image, 0, sizeof invoices_image);
        memset(&ledger_image, 0, sizeof ledger_image);
        memset(&bank_image, 0, sizeof bank_image);
    }
    images_dirty = false;
    invoices_direct_reset();
}

bool invoices_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 3,
                            .module = "invoices.invoices", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    bench_reset(false);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool bench_open_direct(void) {
    bench_reset(true);
    return true;
}

bool invoices_bench_direct(void) {
    return direct_mode;
}

evtest_kit *invoices_bench_kit(void) {
    return &kit;
}

const money_invoices_slice *bench_invoices(void) {
    if (direct_mode) return direct_invoices_view();
    return evtest_state(&kit.bench, "money.invoices", NULL);
}

const money_ledger_shared_ledger *invoices_bench_ledger(void) {
    if (direct_mode) return direct_ledger_entries();
    return evtest_state(&kit.bench, "money.ledger_shared", NULL);
}

const money_bank_bank *invoices_bench_bank(void) {
    if (direct_mode) return direct_bank_requests();
    return evtest_state(&kit.bench, "money.bank", NULL);
}

money_invoices_slice *bench_invoices_image(void) {
    images_dirty = true;
    return &invoices_image.invoices;
}

money_ledger_shared_ledger *bench_ledger_image(void) {
    images_dirty = true;
    return &ledger_image.ledger;
}

money_bank_bank *bench_bank_image(void) {
    images_dirty = true;
    return &bank_image.bank;
}

bool bench_push(void) {
    if (direct_mode) {
        memcpy(invoices_direct_ledger(), &ledger_image.ledger, sizeof ledger_image.ledger);
        memcpy(invoices_direct_bank(), &bank_image.bank, sizeof bank_image.bank);
        return true;
    }
    if (evtest_kit_preset(&kit, "money.ledger_shared", &ledger_image.ledger, sizeof ledger_image.ledger) != EVTEST_OK) {
        return false;
    }
    return evtest_kit_preset(&kit, "money.bank", &bank_image.bank, sizeof bank_image.bank) == EVTEST_OK;
}

bool bench_push_invoices(void) {
    if (direct_mode) {
        memcpy(direct_invoices(), &invoices_image.invoices, sizeof invoices_image.invoices);
        return true;
    }
    return evtest_kit_preset(&kit, "money.invoices", &invoices_image.invoices, sizeof invoices_image.invoices) == EVTEST_OK;
}

void invoices_bench_at(int64_t time_us) {
    request_time_us = time_us;
}

int64_t invoices_bench_time_of(int32_t day) {
    return ((int64_t)day * BENCH_DAY_SECONDS + BENCH_DAY_SECONDS / 2) * BENCH_MICROS;
}

static evtest_rc direct_step(const bench_record *record) {
    invoices_direct_handle(record, request_time_us, &sink);
    for (uint32_t index = 0; index < sink.commits && index < BENCH_RECORDS; index++) {
        if (!invoices_direct_fold(&sink.record[index], request_time_us)) return EVTEST_OUTPUT;
    }
    return EVTEST_OK;
}

evtest_rc invoices_bench_send(const bench_record *record) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = record->bytes,
                          .time_us = request_time_us, .stored = true};
    if (direct_mode) return direct_step(record);
    last_cause = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

evtest_rc invoices_bench_fold(const bench_record *record) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = record->bytes,
                          .time_us = request_time_us, .stored = true};
    if (direct_mode) return invoices_direct_fold(record, request_time_us) ? EVTEST_OK : EVTEST_ARG;
    return evtest_kit_fold(&kit, &event);
}

uint32_t invoices_bench_outputs(void) {
    return direct_mode ? sink.commits : evtest_output_count(&kit.bench);
}

bool invoices_bench_output_at(uint32_t index, bench_record *record) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(record, 0, sizeof *record);
    if (index >= invoices_bench_outputs() || index >= BENCH_RECORDS) return false;
    if (direct_mode) {
        *record = sink.record[index];
        return true;
    }
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.len > BENCH_RECORD_BYTES) return false;
    record->kind = head.kind;
    record->length = head.len;
    memcpy(record->bytes, payload, head.len);
    return true;
}

bool invoices_bench_caused_by_the_request(void) {
    return evtest_outputs_caused_by(&kit.bench, last_cause, request_time_us);
}
