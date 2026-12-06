#ifndef SYSTEMS_MONEY_SHARED_MONEY_VENUE_TESTS_MONEY_VENUE_BENCH_H
#define SYSTEMS_MONEY_SHARED_MONEY_VENUE_TESTS_MONEY_VENUE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_BARMAN = 1,
    BENCH_HOST = 2,
    BENCH_DOOR = 3,
    BENCH_SAMPLE_COUNT = 16,
    BENCH_SAMPLE_BYTES = 256,
    BENCH_FACT_COUNT = 14
};

static const int64_t BENCH_NOW = 1830000000;

typedef struct money_venue_bench_sample {
    uint16_t kind;
    uint32_t length;
    unsigned char bytes[BENCH_SAMPLE_BYTES];
} money_venue_bench_sample;

typedef struct money_venue_bench_place {
    uint8_t position;
    uint8_t slot;
} money_venue_bench_place;

bool money_venue_bench_open(void);
bool money_venue_bench_reset(void);
evtest_kit *money_venue_bench_kit(void);
const money_venue_venue *money_venue_bench_state(void);
const money_venue_people *money_venue_bench_people(void);
evtest_rc money_venue_bench_preset_people(const money_venue_people *people);
evtest_rc money_venue_bench_preset_state(const money_venue_venue *image);
money_venue_venue *money_venue_bench_state_to_change(void);
void money_venue_bench_refusing(bool value);
evtest_rc money_venue_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc money_venue_bench_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us);
void money_venue_bench_fold_direct(uint16_t kind, const void *bytes, uint32_t length);
void money_venue_bench_fold_direct_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us);
evtest_rc money_venue_bench_step(uint16_t kind, const void *bytes, uint32_t length);
void money_venue_bench_sample_of(unsigned index, money_venue_bench_sample *sample);

void money_venue_bench_id(uint8_t identity[16], unsigned number);
void money_venue_bench_series_id(uint8_t identity[16], unsigned number);
int64_t money_venue_bench_start(unsigned night);
bool money_venue_bench_is(core_str_t value, const char *expected);

calendar_event_set money_venue_bench_core(unsigned number, int64_t start, int64_t end, uint8_t brand);
unsigned money_venue_bench_number_of(const money_venue_event *entry);
bool money_venue_bench_event_set(const calendar_event_set *core);
bool money_venue_bench_event(unsigned number, int64_t start, int64_t end);
bool money_venue_bench_draft(unsigned number);
bool money_venue_bench_text(uint16_t kind, unsigned number, const char *text);
bool money_venue_bench_text_of(uint16_t kind, unsigned number, const char *text, uint32_t bytes);
bool money_venue_bench_remove_event(unsigned number);
bool money_venue_bench_link(unsigned event, unsigned series);
bool money_venue_bench_fill_events(unsigned count);
const money_venue_event *money_venue_bench_entry(unsigned number);

evtest_rc money_venue_bench_people_texts(uint32_t person, const char *name, const char *email, bool stored);
evtest_rc money_venue_bench_people_fixed(const people_added *fixed, const char *name, const char *email, bool stored);
evtest_rc money_venue_bench_added_step(uint32_t person, const char *name, const char *email);
evtest_rc money_venue_bench_added(uint32_t person, const char *name, const char *email);
evtest_rc money_venue_bench_named(uint32_t person, const char *name);
evtest_rc money_venue_bench_email_set(uint32_t person, const char *email);
evtest_rc money_venue_bench_removed(uint32_t person);
evtest_rc money_venue_bench_fill_people(uint32_t count);

bool money_venue_bench_position(uint8_t number, const char *name, int32_t pay_cents);
bool money_venue_bench_positions(void);
bool money_venue_bench_defaults(unsigned series, const money_venue_line *lines, unsigned count);
bool money_venue_bench_defaults_at(unsigned series, const money_venue_line *lines, unsigned count, int64_t since_s);
staff_shift_row money_venue_bench_row_fact(unsigned event, money_venue_bench_place place, uint8_t flags, uint32_t person);
bool money_venue_bench_row_fact_fold(const staff_shift_row *row);
bool money_venue_bench_row(unsigned event, money_venue_bench_place place, uint8_t flags, uint32_t person);
bool money_venue_bench_drop_row(unsigned event, money_venue_bench_place place);
bool money_venue_bench_frozen(unsigned event, unsigned series, int64_t start, int64_t end);
const money_venue_held *money_venue_bench_held(unsigned event);
bool money_venue_bench_shifts_event(unsigned event, money_venue_shifts_event *found);
size_t money_venue_bench_view(unsigned event, money_venue_shifts_shift *shifts, size_t cap);
unsigned money_venue_bench_code(const money_venue_shifts_shift *shift);
bool money_venue_bench_scene(void);

#endif
