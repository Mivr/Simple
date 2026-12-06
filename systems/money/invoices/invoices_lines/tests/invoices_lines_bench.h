#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_LINES_TESTS_INVOICES_LINES_BENCH_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_LINES_TESTS_INVOICES_LINES_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/invoices/invoices_lines/invoices_lines.h"

enum { ILB_ANA = 1, ILB_BORIS = 2, ILB_VERA = 3, ILB_UNKNOWN = 9, ILB_HOUR_S = 3600, ILB_MINUTE_S = 60 };

typedef struct ilb_file {
    uint32_t seed;
    const char *path;
    const char *drive_id;
    int64_t modified_utc;
    const char *md5;
    uint32_t size;
    uint8_t mime;
} ilb_file;

typedef struct ilb_reading {
    uint32_t invoice;
    const char *supplier;
    const char *number;
    const char *vat_no;
    const char *note;
    const char *eik;
    const char *bic;
    const char *iban;
    int32_t issued_day;
    int32_t tax_day;
    int32_t due_day;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint16_t currency;
    uint16_t review;
    uint8_t outcome;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t confidence[INVOICES_FIELDS];
} ilb_reading;

typedef struct ilb_correction {
    uint32_t invoice;
    uint32_t person;
    uint16_t fields;
    const char *supplier;
    const char *number;
    const char *iban;
    int32_t gross_cents;
    int32_t issued_day;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t text_missing;
} ilb_correction;

typedef struct ilb_cash_entry {
    int32_t night;
    int32_t cents;
    uint8_t direction;
    uint8_t kind;
    const char *counterparty;
} ilb_cash_entry;


money_invoices_slice *ilb_invoices(void);
money_ledger_shared_ledger *ilb_ledger(void);
money_bank_bank *ilb_bank(void);
money_venue_venue *ilb_venue(void);

int32_t ilb_day(const char *date);
void ilb_set_now(int64_t seconds);
int64_t ilb_time_us(void);

uint32_t ilb_filler(uint32_t seed);
bool ilb_fillers(uint32_t count);
uint32_t ilb_add_file(const ilb_file *file);
ilb_reading ilb_reading_of(uint32_t invoice, const char *eik, const char *issue_date, int32_t gross_cents);
bool ilb_read(const ilb_reading *reading);
uint32_t ilb_invoice(uint32_t seed, const char *eik, const char *issue_date, int32_t gross_cents);
bool ilb_correct(const ilb_correction *correction);
bool ilb_mark(uint32_t invoice, uint32_t person, const char *note);
bool ilb_pay(uint32_t invoice, uint8_t paid_by, uint32_t reference, const char *note);
bool ilb_text_set(uint32_t invoice, uint8_t field, const char *text);
bool ilb_fold_raw(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
money_invoices_record *ilb_record(uint32_t invoice);

uint32_t ilb_cash(const ilb_cash_entry *entry);
bool ilb_void_cash(uint32_t entry);
uint32_t ilb_request(uint8_t status);
bool ilb_set_request(uint32_t request, uint8_t status);
bool ilb_person(uint32_t number, const char *name);
bool ilb_seed_people(void);

typedef void (*ilb_draw)(rows *builder, const invoices_lines_world *world, uint32_t invoice);

void ilb_clear(void);
int64_t ilb_local(const char *date, int32_t hour, int32_t minute);
const char *ilb_shown(ilb_draw draw);
const char *ilb_shown_for(ilb_draw draw, uint32_t invoice);
invoices_lines_world ilb_world(void);

#endif
