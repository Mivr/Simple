#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_WALK_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_WALK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "tools/parity/cases/money/mocase_facts.h"

typedef bool (*mocase_put_fn)(void *context, const ev_type_t *row, const void *payload, size_t size);

typedef struct mocase_sink {
    mocase_put_fn put;
    void *context;
} mocase_sink;

typedef struct mocase_date_time {
    const char *date;
    int32_t hour;
    int32_t minute;
} mocase_date_time;

bool mocase_walk(const mocase_sink *sink, mocase_facts_kind kind);
bool mocase_walk_week(const mocase_sink *sink);
bool mocase_walk_crowd(const mocase_sink *sink);
bool mocase_walk_notices(const mocase_sink *sink);
bool mocase_walk_mark(const mocase_sink *sink, mocase_facts_kind kind);
typedef struct mocase_kind {
    const ev_type_t *rows;
    size_t count;
    uint16_t type;
} mocase_kind;

typedef struct mocase_event_spec {
    const char *uuid;
    int32_t day;
    int32_t hour;
    int32_t hours;
    const char *name;
    uint8_t status;
} mocase_event_spec;

bool mocase_put_row(const mocase_sink *sink, const mocase_kind *kind, const void *payload, size_t size);
bool mocase_day_of(const char *date, int32_t *day);
int64_t mocase_local_utc(const mocase_date_time *when);
int64_t mocase_night_start(int32_t day);
bool mocase_put_event(const mocase_sink *sink, const mocase_event_spec *spec);
mocase_kind mocase_kind_of(const ev_type_t *rows, size_t count, uint16_t type);

#endif
