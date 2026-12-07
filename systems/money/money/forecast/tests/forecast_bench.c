#include "systems/money/money/forecast/tests/forecast_bench.h"

#include <string.h>

enum { AREA_BYTES = 262144, JOURNAL_BYTES = 4194304, MICROS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static forecast_state forecast_instance_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, MONEY_LEDGER_REJECTED, MONEY_LEDGER_REJECTED_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = MONEY_FORECAST_SET, .least = sizeof(money_forecast_set), .entry = &money_forecast_set_entry,
     .handle = refuser_on_set},
};

static const ev_module refuser_module = {.name = "money.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &forecast_module, .state = &forecast_instance_state, .state_bytes = sizeof forecast_instance_state},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {.name = "money", .catalog = &money_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {MONEY_FORECAST_PUT, &money_forecast_put_entry},
};

bool forecast_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "money.forecast",
                            .area = area, .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *forecast_bench_kit(void) {
    return &kit;
}

const forecast_nights *bench_nights(void) {
    return evtest_state(&kit.bench, "money.forecast", NULL);
}

void forecast_bench_refusing(bool value) {
    refusing = value;
}

forecast_record bench_record(int32_t night, int64_t expected_cents, int64_t made_utc) {
    forecast_record record;
    memset(&record, 0, sizeof record);
    record.night = night;
    record.source = MONEY_FORECAST_IMPORT;
    record.expected_cents = expected_cents;
    record.made_utc = made_utc;
    return record;
}

forecast_record bench_every_part(int32_t night, int64_t made_utc) {
    forecast_record record = bench_record(night, 150000, made_utc);
    record.has = FORECAST_PART_LOW | FORECAST_PART_HIGH | FORECAST_PART_BAR | FORECAST_PART_DOOR;
    record.source = MONEY_FORECAST_HAND;
    record.low_cents = 120000;
    record.high_cents = 180000;
    record.bar_cents = 110000;
    record.door_cents = 40000;
    return record;
}

call_request forecast_bench_call(void) {
    call_request call = {.starts = 1, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    call.ticket = (call_ticket){.conn = 0x1122334455667788u, .person = 1, .tool = MONEY_TOOL_SET_NIGHT_FORECAST,
                                .caller = CALL_CALLER_PERSON};
    return call;
}

money_forecast_put bench_put_of(const forecast_record *record) {
    money_forecast_put put;
    memset(&put, 0, sizeof put);
    put.call = forecast_bench_call();
    put.night = record->night;
    put.has = record->has;
    put.low_cents = record->low_cents;
    put.expected_cents = record->expected_cents;
    put.high_cents = record->high_cents;
    put.bar_cents = record->bar_cents;
    put.door_cents = record->door_cents;
    return put;
}

evtest_rc forecast_bench_put(const money_forecast_put *put, int64_t time_us, bool step) {
    evtest_event event = {.kind = MONEY_FORECAST_PUT, .len = sizeof *put, .payload = put, .time_us = time_us,
                          .stored = true};
    return step ? evtest_kit_step(&kit, &event) : evtest_kit_deliver(&kit, &event);
}

evtest_rc bench_put_at(const forecast_record *record, bool step) {
    money_forecast_put put = bench_put_of(record);
    return forecast_bench_put(&put, record->made_utc * MICROS, step);
}

static bool fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

bool bench_store_at(const forecast_record *record, int64_t time_us) {
    money_forecast_set set;
    memcpy(&set, record, sizeof set);
    return fold(MONEY_FORECAST_SET, &set, sizeof set, time_us);
}

bool bench_store(const forecast_record *record) {
    return bench_store_at(record, record->made_utc * MICROS);
}

bool bench_clear(int32_t night) {
    money_forecast_cleared cleared = {.night = night};
    return fold(MONEY_FORECAST_CLEARED, &cleared, sizeof cleared, (int64_t)BENCH_MADE * MICROS);
}

bool forecast_bench_reject(void) {
    money_forecast_rejected rejected = {.night = BENCH_NIGHT, .command = MONEY_FORECAST_COMMAND_PUT,
                                        .reason = FORECAST_REJECT_BAD_AMOUNT};
    return fold(MONEY_FORECAST_REJECTED, &rejected, sizeof rejected, (int64_t)BENCH_MADE * MICROS);
}

bool forecast_bench_preset(const forecast_nights *nights) {
    return evtest_kit_preset(&kit, "money.forecast", nights, sizeof *nights) == EVTEST_OK;
}

bool forecast_bench_fill(uint32_t count, int32_t first_night) {
    static forecast_nights filled;
    memset(&filled, 0, sizeof filled);
    for (uint32_t index = 0; index < count && index < FORECAST_CAP; index++)
        filled.record[index] = bench_record(first_night + (int32_t)index, 1000 + index, BENCH_MADE);
    filled.n_nights = count;
    return forecast_bench_preset(&filled);
}

uint32_t forecast_bench_count(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t forecast_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    return evtest_output(&kit.bench, index, &head, &payload) ? head.kind : EV_NO_KIND;
}

static bool is_output(uint32_t index, uint16_t kind, const void *payload, uint32_t length) {
    evtest_expect expected = {.kind = kind, .len = length, .payload = payload};
    return evtest_output_is(&kit.bench, index, &expected);
}

bool bench_is_set(uint32_t index, const forecast_record *record) {
    money_forecast_set set;
    memcpy(&set, record, sizeof set);
    return is_output(index, MONEY_FORECAST_SET, &set, sizeof set);
}

bool forecast_bench_is_rejected(uint32_t index, int32_t night, uint8_t reason) {
    money_forecast_rejected rejected = {.night = night, .command = MONEY_FORECAST_COMMAND_PUT, .reason = reason};
    return is_output(index, MONEY_FORECAST_REJECTED, &rejected, sizeof rejected);
}

bool forecast_bench_is_answered(uint32_t index, const bench_answer *answer) {
    money_answered_money answered = {.call = forecast_bench_call(), .night = answer->night, .outcome = answer->outcome,
                                     .reason = answer->reason};
    if (answer->replaced != NULL) {
        answered.replaced = 1;
        answered.replaced_made_utc = answer->replaced->made_utc;
        answered.replaced_expected_cents = answer->replaced->expected_cents;
        answered.replaced_source = answer->replaced->source;
    }
    return is_output(index, MONEY_ANSWERED_MONEY, &answered, sizeof answered);
}

bool bench_only_answer(const bench_answer *answer) {
    return forecast_bench_count() == 1 && forecast_bench_is_answered(0, answer);
}

bool forecast_bench_refused_with(int32_t night, uint8_t reason) {
    bench_answer answer = {.outcome = MONEY_OUTCOME_REFUSED, .reason = reason, .night = night};
    return forecast_bench_count() == 2 && forecast_bench_is_rejected(0, night, reason) && forecast_bench_is_answered(1, &answer);
}

uint8_t bench_reason_of(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != MONEY_FORECAST_REJECTED) return 0;
    return payload[offsetof(money_forecast_rejected, reason)];
}
