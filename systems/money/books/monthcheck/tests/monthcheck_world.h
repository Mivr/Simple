#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_WORLD_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_WORLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/monthcheck/monthcheck.h"

enum {
    WORLD_PERSON = 41,
    WORLD_EUR = 978,
    WORLD_BGN = 975,
    WORLD_NOON = 43200,
    WORLD_FIRST = 0,
    WORLD_SECOND = 1,
    WORLD_TITLE_BYTES = 64,
    WORLD_OUTPUTS = 4,
    WORLD_OUTPUT_BYTES = 256
};

enum {
    WORLD_TO_MINE = 0,
    WORLD_TO_RECON = 1,
    WORLD_TO_FISCAL = 2,
    WORLD_TO_LEDGER = 3,
    WORLD_TO_SALES = 4,
    WORLD_TO_VENUE = 5,
    WORLD_TO_BANK = 6,
    WORLD_TO_MONTHS = 7
};

typedef struct world_states {
    monthcheck_state mine;
    recon_state recon;
    fiscal_state fiscal;
    money_ledger_shared_state ledger;
    money_invoices_state invoices;
    money_sales_shared_state sales;
    money_venue_state venue;
    bankbook_state bankbook;
    monthend_state monthend;
    uint64_t next_seq;
    uint32_t opened;
    uint32_t refused;
} world_states;

typedef struct world_statement_spec {
    uint8_t account;
    const char *from;
    const char *until;
    int64_t opening;
    int64_t closing;
    uint32_t lines;
    uint32_t file;
} world_statement_spec;

typedef struct world_invoice_spec {
    uint8_t state;
    uint8_t kind;
    int32_t gross;
    uint16_t currency;
    const char *tax_day;
    const char *seen_day;
} world_invoice_spec;

typedef struct world_report_spec {
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    const char *month;
    const int64_t *amounts;
    uint32_t file;
} world_report_spec;

typedef struct world_mark_spec {
    const char *month;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    int64_t decided_s;
} world_mark_spec;

typedef struct world_shift_spec {
    const char *night;
    uint8_t slot;
    uint8_t flags;
    uint32_t person;
    int32_t pay;
} world_shift_spec;

typedef struct world_raise {
    uint16_t kind;
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    char title[WORLD_TITLE_BYTES + 1];
    int64_t amount_cents;
} world_raise;

typedef struct world_output {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[WORLD_OUTPUT_BYTES];
} world_output;

int32_t world_day(const char *text);
int64_t world_utc(const char *day, int32_t second_of_day);
void world_use(uint32_t index);
world_states *world_now(void);
void world_reset(void);
monthcheck_inputs monthcheck_world_inputs(void);
bool world_fold(uint8_t target, uint16_t kind, const void *payload, uint32_t length);
void world_time(int64_t time_s);
void world_clock_us(int64_t time_us);
int64_t world_time_us(void);
void world_replay(void);
bool world_check(const char *month, const char *today, monthcheck_list *list);
bool world_figures(const char *month, books_month_figures *figures);

uint32_t world_send(uint16_t kind, const void *payload, uint32_t length);
const world_output *world_output_at(uint32_t index);
uint32_t world_wakes(void);
uint32_t world_tick(int64_t now_s, world_raise *raise);
uint32_t world_tick_alone(int64_t now_s);
bool world_deliver(const world_output *output);

uint8_t world_account(const char *opened, const char *closed);
uint16_t world_statement(const world_statement_spec *spec);
uint32_t monthcheck_world_line(uint8_t account, uint16_t statement, const char *day, int64_t amount);
uint32_t world_match(uint8_t kind, uint32_t ref, int64_t amount, const char *money_day);
bool monthcheck_world_reason(uint32_t match, uint8_t reason, uint8_t undocumented, int64_t amount);
uint8_t world_device(uint8_t register_kind, uint8_t mirror, const char *from);
bool world_report(const world_report_spec *spec);
bool world_mark(const world_mark_spec *spec);
bool world_close(const char *month, int64_t decided_s);
bool world_reopen(const char *month, int64_t decided_s);

uint32_t monthcheck_world_cash(const char *night, uint8_t direction, int32_t amount);
bool world_count(const char *night);
uint32_t monthcheck_world_invoice(const world_invoice_spec *spec);
bool world_invoice_texts(uint32_t invoice);
bool world_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card);
bool world_shift(const world_shift_spec *spec);
bool world_clean_month(void);

#endif
