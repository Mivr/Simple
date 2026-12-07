#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/cardpay/tests/cardpay_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 4194304 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static money_bank_state shared_state;
static money_bank_state before;
static evtest_kit kit;
static bool refusing;
static int64_t step_time_us = (int64_t)BENCH_NOW * BENCH_MICROSECONDS;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, BANK_CARDPAY_PUT_SALE, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale), .entry = &bank_cardpay_sale_set_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark), .entry = &bank_cardpay_taken_up_to_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_CARDPAY_REJECTED, .least = sizeof(bank_cardpay_rejected), .entry = &bank_cardpay_rejected_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "bank.refuser", .handlers = refuser_handlers, .handler_count = 3};

static const ev_instance instances[] = {
    {.module = &cardpay_module},
    {.module = &refuser_module},
};

static const ev_instance shared[] = {
    {.module = &money_bank_module, .state = &shared_state, .state_bytes = sizeof shared_state},
};

static const ev_subsystem subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {BANK_CARDPAY_PUT_SALE, &bank_cardpay_put_sale_entry},
    {BANK_CARDPAY_PUT_TAKEN_UP_TO, &bank_cardpay_put_taken_up_to_entry},
};

bool cardpay_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "bank.cardpay", .area = area, .area_bytes = sizeof area,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    step_time_us = (int64_t)BENCH_NOW * BENCH_MICROSECONDS;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *cardpay_bench_kit(void) {
    return &kit;
}

const money_bank_bank *cardpay_bench_bank(void) {
    return &shared_state.bank;
}

bool cardpay_bench_preset(const money_bank_bank *image) {
    return evtest_kit_preset(&kit, "money.bank", image, sizeof *image) == EVTEST_OK;
}

void cardpay_bench_refusing(bool value) {
    refusing = value;
}

void cardpay_bench_set_time(int64_t time_us) {
    step_time_us = time_us;
}

bool cardpay_bench_refold_same(void) {
    memcpy(&before, &shared_state, sizeof before);
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return memcmp(&before, &shared_state, sizeof before) == 0;
}

uint32_t cardpay_bench_send(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = step_time_us, .stored = true};
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) return BENCH_STEP_FAILED;
    return evtest_output_count(&kit.bench);
}

uint32_t cardpay_bench_put_sale(const bank_cardpay_sale *sale) {
    return cardpay_bench_send(BANK_CARDPAY_PUT_SALE, sale, sizeof *sale);
}

unsigned bench_put_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return cardpay_bench_send(BANK_CARDPAY_PUT_TAKEN_UP_TO, &mark, sizeof mark);
}

bool bench_seed(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = step_time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool bench_seed_sale(const bank_cardpay_sale *sale) {
    return bench_seed(BANK_CARDPAY_SALE_SET, sale, sizeof *sale);
}

bool bench_seed_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return bench_seed(BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

uint32_t cardpay_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

static const unsigned char *output_of(uint32_t index, ev_head *head) {
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, head, &payload)) return NULL;
    return payload;
}

uint16_t cardpay_bench_kind(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? BENCH_NO_KIND : head.kind;
}

int64_t cardpay_bench_time(uint32_t index) {
    ev_head head;
    return output_of(index, &head) == NULL ? INT64_MIN : head.time_us;
}

const unsigned char *cardpay_bench_payload(uint32_t index) {
    ev_head head;
    return output_of(index, &head);
}

bank_cardpay_rejected cardpay_bench_rejected(void) {
    bank_cardpay_rejected rejected;
    const unsigned char *payload = cardpay_bench_payload(0);
    memset(&rejected, 0xFF, sizeof rejected);
    if (payload != NULL && cardpay_bench_kind(0) == BANK_CARDPAY_REJECTED) memcpy(&rejected, payload, sizeof rejected);
    return rejected;
}

bank_cardpay_sale bench_sale_out(void) {
    bank_cardpay_sale sale;
    const unsigned char *payload = cardpay_bench_payload(0);
    memset(&sale, 0xFF, sizeof sale);
    if (payload != NULL && cardpay_bench_kind(0) == BANK_CARDPAY_SALE_SET) memcpy(&sale, payload, sizeof sale);
    return sale;
}

bool cardpay_bench_refused_with(uint32_t emitted, uint8_t reason) {
    return emitted == 1 && cardpay_bench_kind(0) == BANK_CARDPAY_REJECTED && cardpay_bench_rejected().reason == reason;
}

int64_t cardpay_bench_start(int32_t night) {
    return eutime_night_start_utc(night, MONEY_BANK_UTC_OFFSET_S);
}

int64_t bench_evening(int32_t night) {
    return cardpay_bench_start(night) + BENCH_EVENING_S;
}

void cardpay_bench_id(uint8_t sale_id[BANK_ID_BYTES], uint32_t number) {
    memset(sale_id, 0, BANK_ID_BYTES);
    memcpy(sale_id, &number, sizeof number);
    sale_id[BANK_ID_BYTES - 1u] = 0xC4;
}

bank_cardpay_sale bench_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents) {
    bank_cardpay_sale sale;
    memset(&sale, 0, sizeof sale);
    cardpay_bench_id(sale.sale_id, number);
    sale.ins_utc = ins_utc;
    sale.night = eutime_night(ins_utc, MONEY_BANK_UTC_OFFSET_S);
    sale.amount_cents = amount_cents;
    sale.terminal = BENCH_TERMINAL;
    sale.status = BANK_SALE_FINISHED;
    sale.type = MONEY_BANK_TYPE_CHARGE;
    sale.flags = BANK_SALE_TILL;
    return sale;
}

bank_cardpay_sale cardpay_bench_sale(uint32_t number, int32_t night, int32_t amount_cents) {
    return bench_sale_at(number, bench_evening(night), amount_cents);
}
