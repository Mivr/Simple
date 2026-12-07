#ifndef SYSTEMS_MONEY_MONEY_VIEW_MONEY_TESTS_VIEW_MONEY_BENCH_H
#define SYSTEMS_MONEY_MONEY_VIEW_MONEY_TESTS_VIEW_MONEY_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/money/forecast/forecast.h"
#include "systems/money/money/view_money/view_money.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { VMB_HOUR_S = 3600, VMB_MINUTE_S = 60, VMB_TEXT_MAX = 4096, VMB_BOOK_BYTES = 70000 };

typedef struct vmb_figures {
    int64_t bar;
    int64_t door;
    int64_t other_register;
    int64_t cash;
    int64_t card;
    int64_t other_payment;
    int64_t tips;
    uint32_t receipts;
    uint32_t refunds;
    uint32_t voided;
    uint32_t open;
    uint32_t refused;
    int64_t open_cents;
} vmb_figures;

typedef struct vmb_reply {
    bool is_error;
    const char *text;
} vmb_reply;

typedef struct vmb_direct_run {
    unsigned char bytes[VMB_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t reads_missing;
} vmb_direct_run;

bool vmb_open(void);
bool vmb_reset(void);
const evtest *vmb_get(void);
evtest_kit *vmb_kit(void);

money_sales_shared_sales *vmb_sales(void);
money_venue_venue *vmb_venue(void);
forecast_nights *vmb_forecasts(void);

int32_t vmb_night(const char *date);
int64_t vmb_local(const char *date, int32_t hour, int32_t minute);
int64_t vmb_night_start(const char *date);
int64_t vmb_night_end(const char *date);
void vmb_set_now(int64_t seconds);
void vmb_set_time_us(int64_t time_us);

money_sales_shared_night *vmb_record(int32_t night);
bool vmb_receipts(int32_t night, const vmb_figures *figures);
bool vmb_totals(int32_t night, int64_t bar_cents, int64_t door_cents);
void vmb_taken(int64_t up_to_utc);
bool vmb_forecast(const char *date, uint8_t source, int64_t made_utc, int64_t expected_cents);
bool vmb_forecast_parts(const char *date, uint8_t has, const int64_t parts[4]);
bool vmb_event(const char *uuid, const char *date, int32_t start_hour, const char *name);
bool vmb_event_status(const char *uuid, uint8_t status);
bool vmb_draft(const char *uuid, const char *name);
bool vmb_identity(const char *uuid, uint8_t identity[16]);
bool vmb_example_week(void);
evtest_rc vmb_publish(void);
evtest_rc vmb_publish_venue(void);
void vmb_hold(bool hold);

money_answered_money vmb_answered(uint16_t tool, uint8_t outcome);
money_answered_money vmb_get_night(const char *date);
money_answered_money vmb_list(const char *from_date, const char *to_date, uint16_t offset);
money_answered_money vmb_set(uint8_t outcome, const char *date);

evtest_rc vmb_deliver(const money_answered_money *answered, const char *tail);
evtest_rc vmb_deliver_bytes(const money_answered_money *answered, const unsigned char *tail, uint32_t length);
bool vmb_rendered(core_str_t *text, bool *is_error);
bool vmb_shows(const money_answered_money *answered);
const char *vmb_text(void);
size_t vmb_text_bytes(void);
bool vmb_is_error(void);
bool vmb_text_is(const char *expected);
bool vmb_reply_is(const money_answered_money *answered, const char *tail, const vmb_reply *reply);
bool vmb_payload_is(const unsigned char *payload, uint32_t bytes, const vmb_reply *reply, core_str_t text);
size_t vmb_lines_starting(const char *prefix);
bool vmb_has(const char *part);
const char *vmb_run(const money_answered_money *answered, bool *is_error);

void vmb_direct(const money_answered_money *answered, const char *tail, uint32_t tail_bytes, vmb_direct_run *run);
bool vmb_direct_text(const vmb_direct_run *run, core_str_t *text, bool *is_error);

#endif
