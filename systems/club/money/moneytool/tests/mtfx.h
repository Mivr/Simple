#ifndef MONEYTOOL_TESTS_MTFX_H
#define MONEYTOOL_TESTS_MTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/money/moneytool/moneytool.h"

typedef struct {
    uint8_t reg;
    uint8_t status;
    uint8_t kind;
    int32_t cash;
    int32_t card;
    int32_t other;
    int32_t tip;
} mtfx_receipt_t;

bool mtfx_open(int64_t now_utc);
void mtfx_set_now(int64_t now_utc);
club_env_t mtfx_env(void);
bool mtfx_bind(const club_env_t *env);

int32_t mtfx_night(const char *date);
int64_t mtfx_local(const char *date, int32_t hour, int32_t minute);
int64_t mtfx_night_start(const char *date);
int64_t mtfx_night_end(const char *date);

bool mtfx_event(const char *uuid, const char *date, int32_t start_hour, int32_t hours, const char *name,
                uint8_t status);
bool mtfx_draft_event(const char *uuid, const char *name);
bool mtfx_receipts(uint32_t first_id, uint32_t count, const char *date, const mtfx_receipt_t *receipt);
bool mtfx_totals(int32_t night, int64_t bar_cents, int64_t door_cents);
bool mtfx_taken(int64_t up_to_utc);
bool mtfx_forecast(const char *date, uint8_t source, int64_t made_utc, int64_t expected_cents, uint8_t has,
                   const int64_t parts[4]);

bool mtfx_example_week(void);

const char *mtfx_call(const char *tool, const char *arguments, bool *is_error);
size_t mtfx_text_len(void);
#endif
