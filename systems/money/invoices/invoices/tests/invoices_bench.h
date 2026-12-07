#ifndef SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_BENCH_H
#define SYSTEMS_MONEY_INVOICES_INVOICES_TESTS_INVOICES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/invoices/invoices/invoices.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 4,
    BENCH_PERSON = 7,
    BENCH_READER = 5,
    BENCH_TOOL = 3,
    BENCH_DAY = 20790,
    BENCH_DAY_SECONDS = 86400,
    BENCH_MICROS = 1000000,
    BENCH_RECORD_BYTES = 2048,
    BENCH_RECORDS = 8,
    BENCH_EURO = 978
};

typedef struct bench_record {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

typedef struct bench_file {
    invoices_submit_file file;
    const char *path;
    const char *drive_id;
} bench_file;

typedef struct bench_reading {
    invoices_submit_reading reading;
    const char *supplier;
    const char *number;
    const char *vat_no;
    const char *note;
} bench_reading;

typedef struct bench_correction {
    invoices_correct correct;
    const char *supplier;
    const char *number;
    const char *vat_no;
} bench_correction;

typedef struct bench_parts {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const char *texts[4];
} bench_parts;

bool invoices_bench_open(void);
bool bench_open_direct(void);
bool invoices_bench_direct(void);
evtest_kit *invoices_bench_kit(void);
const money_invoices_slice *bench_invoices(void);
const money_ledger_shared_ledger *invoices_bench_ledger(void);
const money_bank_bank *invoices_bench_bank(void);
money_invoices_slice *bench_invoices_image(void);
money_ledger_shared_ledger *bench_ledger_image(void);
money_bank_bank *bench_bank_image(void);
bool bench_push(void);
bool bench_push_invoices(void);
void invoices_bench_at(int64_t time_us);
int64_t invoices_bench_time_of(int32_t day);

call_request invoices_bench_call(uint32_t person);
void invoices_bench_pack(const bench_parts *parts, bench_record *record);
evtest_rc invoices_bench_send(const bench_record *record);
evtest_rc bench_send_parts(const bench_parts *parts);
evtest_rc invoices_bench_fold(const bench_record *record);

uint32_t invoices_bench_outputs(void);
bool invoices_bench_output_at(uint32_t index, bench_record *record);
uint16_t invoices_bench_kind(uint32_t index);
bool invoices_bench_find(uint16_t kind, uint32_t nth, bench_record *record);
uint32_t bench_count_of(uint16_t kind);
invoices_answered_files bench_files_answer(void);
invoices_answered_list bench_list_answer(void);
invoices_rejected invoices_bench_rejected(void);
bool invoices_bench_caused_by_the_request(void);

bench_file bench_file_of(uint32_t number);
bench_reading bench_read_of(uint32_t invoice);
bench_reading bench_other_of(uint32_t invoice, uint8_t outcome, const char *note);
bench_correction bench_correction_of(uint32_t invoice, uint16_t fields);
invoices_link_payment bench_link_of(uint32_t invoice, uint8_t paid_by, uint32_t entry, uint16_t note_len);

evtest_rc bench_send_file(const bench_file *file);
evtest_rc bench_send_reading(const bench_reading *reading);
evtest_rc bench_send_correction(const bench_correction *correction);
evtest_rc bench_send_link(const invoices_link_payment *link, const char *note);
evtest_rc bench_send_unlink(uint32_t invoice);
evtest_rc bench_send_mark(uint32_t invoice, const char *note);
evtest_rc bench_send_set(const invoices_set_payment *set, const char *note);

uint32_t invoices_bench_add_file(uint32_t number);
uint32_t bench_add_read(uint32_t number);
uint8_t bench_refusal(void);
uint8_t invoices_bench_result(void);
uint32_t bench_ledger_entry(uint8_t direction, uint8_t flags);
uint32_t bench_bank_request(uint8_t status);

const char *invoices_bench_repeat(const char *unit, uint32_t times);
bool bench_text_is(core_str_t text, const char *expected);

#endif
