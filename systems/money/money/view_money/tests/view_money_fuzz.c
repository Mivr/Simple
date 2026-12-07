#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/tests/view_money_bench.h"
#include "systems/money/money/view_money/tests/view_money_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 200, MIN_BYTES = 8, RECORDS_MAX = 12, FAR_SLOT = 400, KIT_EVERY = 64 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

typedef struct fuzz_case {
    money_answered_money answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    int64_t time_us;
} fuzz_case;

static const int64_t amounts[] = {0, 1, -1, 100, 12345, -99999, 100000000, INT64_MAX, INT64_MIN, INT64_MAX - 1, INT64_MIN + 1,
                                  7000000000000000000, -7000000000000000000};
static const uint32_t counts[] = {0, 1, 5, 4096, UINT32_MAX};
static const uint8_t sources[] = {0, 1, 1, 1, 2, 2, 3, 255};
static const uint8_t flag_bytes[] = {0, 1, 2, 3, 4, 5, 8, 9, 15, 255, 6, 12};
static const uint8_t outcomes[] = {0, 1, 1, 1, 2, 3, 4, 5, 6, 7, 255};
static const char *const names[] = {"", "Example Night", "a\tb\x01\x7f", "\xFF\xC3(", "Late Room", "Friday Session",
                                    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", "Two Words Here", "\xE2\x82\xAC"};
static const int64_t spans[] = {-1, 0, 1, 3600, 18000, 86400, 172800, 400000000, INT64_MAX};
static const int64_t taken_marks[] = {0, INT64_MIN, INT64_MAX, -1, 1, 1796443200, 1796443199, 1796529600, 1796000000};
static const int64_t clocks_us[] = {0, INT64_MIN, INT64_MAX, -1, 1796378400000000, 1796378399999999, 1796443200000000,
                                    1796443199999999, 1796529600000000, 1790000000000000, 1799000000000000};

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(reader *source) {
    return source->position < source->size ? source->data[source->position++] : 0;
}

static size_t pick(reader *source, size_t count) {
    return (size_t)take(source) % count;
}

static int32_t night_of(reader *source) {
    static int32_t base;
    uint8_t choice = take(source);
    if (base == 0) base = vmb_night("2026-12-04");
    if (choice % 16u == 0u) return MONEY_NIGHT_MIN;
    if (choice % 16u == 1u) return MONEY_NIGHT_MAX;
    if (choice % 16u == 2u) return (int32_t)((choice * 7919u) % 100000u) - 20000;
    return base + (int32_t)(choice % 12u) - 3;
}

static void stage_sales(reader *source) {
    money_sales_shared_sales *sales = vmb_sales();
    uint8_t count = take(source) % (RECORDS_MAX + 1u);
    int32_t night = night_of(source);
    for (uint8_t index = 0; index < count; index++) {
        money_sales_shared_night *record = &sales->nights[index];
        record->night = night + (int32_t)index;
        record->source = sources[pick(source, sizeof sources)];
        record->totals_dropped = take(source) % 3u;
        record->bar_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->door_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->other_reg_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->cash_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->card_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->other_pay_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->tip_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->open_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->receipts = counts[pick(source, sizeof counts / sizeof counts[0])];
        record->refunds = counts[pick(source, sizeof counts / sizeof counts[0])];
        record->voided = counts[pick(source, sizeof counts / sizeof counts[0])];
        record->open = counts[pick(source, sizeof counts / sizeof counts[0])] % 4u;
        record->refused = counts[pick(source, sizeof counts / sizeof counts[0])] % 4u;
    }
    sales->n_nights = count;
    sales->taken_up_to_utc = taken_marks[pick(source, sizeof taken_marks / sizeof taken_marks[0])];
}

static void stage_forecasts(reader *source) {
    forecast_nights *table = vmb_forecasts();
    uint8_t count = take(source) % (RECORDS_MAX + 1u);
    int32_t night = night_of(source);
    for (uint8_t index = 0; index < count; index++) {
        forecast_record *record = &table->record[index];
        record->night = night + (int32_t)index;
        record->has = flag_bytes[pick(source, sizeof flag_bytes)];
        record->source = sources[pick(source, sizeof sources)];
        record->low_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->expected_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->high_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->bar_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->door_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
        record->made_utc = taken_marks[pick(source, sizeof taken_marks / sizeof taken_marks[0])];
    }
    table->n_nights = count;
}

static int64_t end_after(int64_t start, uint8_t shape, reader *source) {
    int64_t span = spans[pick(source, sizeof spans / sizeof spans[0])];
    if (shape % 5u == 0u) return start - 1;
    return span > INT64_MAX - start ? INT64_MAX : start + span;
}

static void stage_event(money_venue_event *entry, reader *source) {
    uint8_t shape = take(source);
    const char *name = names[pick(source, sizeof names / sizeof names[0])];
    int32_t night = night_of(source);
    memset(entry, 0, sizeof *entry);
    entry->used = (shape & 7u) == 0u ? 0u : 1u;
    entry->core.event_id[15] = take(source) % 6u;
    entry->core.start_utc = eutime_night_start_utc(night, MONEY_VENUE_UTC_OFFSET_S) + (int64_t)(shape >> 3) * 600 - 3000;
    entry->core.end_utc = end_after(entry->core.start_utc, shape, source);
    entry->core.brand = (uint8_t)(shape % 9u == 0u ? 0u : (shape % 9u == 1u ? 255u : 1u));
    entry->core.status = (uint8_t)((shape % 4u == 0u) ? 3u : (shape % 4u == 1u ? 255u : 1u));
    memcpy(entry->name, name, strlen(name) < sizeof entry->name ? strlen(name) : sizeof entry->name);
}

static void stage_venue(reader *source) {
    money_venue_venue *venue = vmb_venue();
    uint8_t count = take(source) % (RECORDS_MAX + 1u);
    for (uint8_t index = 0; index < count; index++) stage_event(&venue->calendar.events[index], source);
    if ((take(source) & 7u) == 0u) stage_event(&venue->calendar.events[FAR_SLOT], source);
    venue->calendar.n_events = count;
}

static void clear_staged(void) {
    money_sales_shared_sales *sales = vmb_sales();
    money_venue_venue *venue = vmb_venue();
    forecast_nights *table = vmb_forecasts();
    memset(sales->nights, 0, sizeof sales->nights[0] * RECORDS_MAX);
    sales->n_nights = 0;
    sales->taken_up_to_utc = 0;
    memset(table->record, 0, sizeof table->record[0] * RECORDS_MAX);
    table->n_nights = 0;
    memset(venue->calendar.events, 0, sizeof venue->calendar.events[0] * RECORDS_MAX);
    memset(&venue->calendar.events[FAR_SLOT], 0, sizeof venue->calendar.events[0]);
    venue->calendar.n_events = 0;
}

static void answered_from(fuzz_case *current, reader *source) {
    uint8_t shape = take(source);
    money_answered_money *answered = &current->answered;
    *answered = vmb_answered((uint16_t)(shape % 4u), outcomes[pick(source, sizeof outcomes)]);
    if ((shape & 0x40u) != 0u) answered->call.ticket.tool = take(source);
    answered->night = night_of(source);
    answered->first_night = night_of(source);
    answered->last_night = (shape & 0x80u) != 0u ? night_of(source) : answered->first_night + (int32_t)(take(source) % 66u) - 2;
    answered->offset = (uint16_t)(take(source) % 66u);
    answered->reason = (uint8_t)(take(source) % 8u);
    answered->replaced = take(source) % 3u;
    answered->replaced_source = sources[pick(source, sizeof sources)];
    answered->replaced_made_utc = taken_marks[pick(source, sizeof taken_marks / sizeof taken_marks[0])];
    answered->replaced_expected_cents = amounts[pick(source, sizeof amounts / sizeof amounts[0])];
    current->time_us = clocks_us[pick(source, sizeof clocks_us / sizeof clocks_us[0])];
}

static void tail_from(fuzz_case *current, reader *source) {
    uint8_t choice = take(source);
    current->tail_bytes = choice % TAIL_CAP;
    for (uint32_t index = 0; index < current->tail_bytes; index++) current->tail[index] = take(source);
    current->answered.text_bytes = (choice & 1u) == 0u ? (uint16_t)current->tail_bytes : (uint16_t)(take(source) % 7u);
}

static bool reply_agrees(const vm_result *expected, const unsigned char *payload, uint32_t bytes) {
    static char rendered[ROWS_TEXT_MAX + 1];
    core_buf_t buffer;
    call_reply fixed;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.bytes != bytes - CALL_REPLY_BYTES || fixed.overflow != 0u) return false;
    require(core_buf_init(&buffer, rendered, ROWS_TEXT_MAX));
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    if ((fixed.is_error != 0u) != expected->is_error || core_buf_len(&buffer) != expected->used) return false;
    if (memcmp(core_buf_cstr(&buffer), expected->text, expected->used) == 0) return true;
    (void)fprintf(stderr, "expected\n%.*s\ngot\n%.*s\n", (int)expected->used, expected->text, (int)core_buf_len(&buffer),
                  core_buf_cstr(&buffer));
    return false;
}

static void expected_for(vm_result *expected, const fuzz_case *current) {
    vm_input input = {.answered = &current->answered, .sales = vmb_sales(), .venue = vmb_venue(),
                      .forecasts = vmb_forecasts(), .time_us = current->time_us, .tail = current->tail,
                      .tail_bytes = current->tail_bytes};
    view_money_vm_compute(expected, &input);
}

static void check_direct(const fuzz_case *current) {
    static vmb_direct_run run;
    static vm_result expected;
    vmb_set_time_us(current->time_us);
    vmb_direct(&current->answered, (const char *)current->tail, current->tail_bytes, &run);
    expected_for(&expected, current);
    require(run.reserves == 1u && run.commits == 1u && run.reserved_kind == MONEY_CALL_REPLY);
    require(reply_agrees(&expected, run.bytes, run.reserved_bytes));
}

static void check_kit(const fuzz_case *current) {
    static vm_result expected;
    ev_head head;
    const unsigned char *payload = NULL;
    vmb_set_time_us(current->time_us);
    require(vmb_deliver_bytes(&current->answered, current->tail, current->tail_bytes) == EVTEST_OK);
    require(evtest_output_count(vmb_get()) == 1u);
    require(evtest_output(vmb_get(), 0, &head, &payload) && head.kind == MONEY_CALL_REPLY);
    expected_for(&expected, current);
    require(reply_agrees(&expected, payload, head.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    static bool opened;
    static uint32_t runs;
    reader source = {.data = data, .size = size};
    if (size < MIN_BYTES) return 0;
    if (!opened) opened = vmb_reset();
    require(opened);
    clear_staged();
    answered_from(&current, &source);
    stage_sales(&source);
    stage_forecasts(&source);
    stage_venue(&source);
    tail_from(&current, &source);
    check_direct(&current);
    if (++runs % KIT_EVERY == 0u && current.answered.text_bytes == current.tail_bytes) check_kit(&current);
    return 0;
}
