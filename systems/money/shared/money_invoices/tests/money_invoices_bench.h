#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_BENCH_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_TESTS_MONEY_INVOICES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/shared/money_invoices/money_invoices.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_PERSON = 7,
    BENCH_NOW_S = 1781000000,
    BENCH_DAY_S = 86400,
    BENCH_FOUND_AGO_DAYS = 20,
    BENCH_GROSS = 43737,
    BENCH_NET = 36448,
    BENCH_VAT = 7289,
    BENCH_CONFIDENCE = 90
};

typedef struct bench_words {
    const char *supplier;
    const char *number;
    const char *vat_no;
    const char *note;
    const char *eik;
    const char *bic;
    const char *iban;
} bench_words;

typedef struct bench_tail {
    const unsigned char *bytes;
    uint32_t length;
} bench_tail;

typedef struct bench_fact {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const bench_tail *tail;
} bench_fact;

typedef struct bench_raw {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    const unsigned char *bytes;
} bench_raw;

extern const char bench_supplier[];
extern const char bench_supplier_cyrillic[];
extern const char bench_number[];
extern const char bench_eik[];
extern const char bench_eik_other[];
extern const char bench_vat_no[];
extern const char money_invoices_bench_iban[];
extern const char bench_iban_other[];
extern const char bench_bic[];
extern const char bench_path[];
extern const char bench_drive_id[];

bool money_invoices_bench_open(void);
evtest_kit *money_invoices_bench_kit(void);
const money_invoices_slice *bench_slice(void);
money_invoices_slice *bench_slice_to_change(void);
void money_invoices_bench_refusing(bool value);
bool money_invoices_bench_refold(void);
bool money_invoices_bench_preset(const money_invoices_slice *state);
void money_invoices_bench_time(int64_t seconds);
void bench_time_unknown(void);
bool bench_only_counted(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail);
int32_t bench_today(void);
int32_t bench_found_day(void);
uint32_t bench_logged(void);
void money_invoices_bench_replay_into(money_invoices_slice *state);
evtest_rc bench_fold_raw(uint16_t kind, const unsigned char *bytes, uint32_t length, int64_t time_us);
void bench_direct_raw_into(money_invoices_slice *state, const bench_raw *raw);
bool bench_is(core_str_t text, const char *expected);
uint16_t bench_bit(uint8_t field);

evtest_rc bench_fold_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail);
evtest_rc bench_step_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail);
void bench_direct_tail_into(money_invoices_slice *state, const bench_fact *fact);
bool bench_twice_same(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail);
bench_tail bench_tail_of(const char *first, const char *second, const char *third, const char *fourth);

bench_words bench_words_all(void);
bench_words bench_words_none(void);
void bench_checksum(uint32_t seed, uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
invoices_file_added bench_file(uint32_t invoice, uint32_t seed);
invoices_reading_set bench_reading(uint32_t invoice, int32_t issued_day, int32_t due_day);
invoices_corrected bench_correction(uint32_t invoice, uint16_t fields);
invoices_marked bench_marked(uint32_t invoice, const char *note);
invoices_payment_set bench_payment(uint32_t invoice, uint8_t paid_by, uint32_t reference);
invoices_text_set bench_text_set(uint32_t invoice, uint8_t field, const char *text);
invoices_rejected bench_rejection(uint32_t invoice);

evtest_rc bench_add_file(uint32_t invoice, uint32_t seed);
evtest_rc bench_read(const invoices_reading_set *reading, const bench_words *words);
evtest_rc bench_correct(const invoices_corrected *correction, const bench_words *words);
evtest_rc money_invoices_bench_outcome(uint32_t invoice, uint8_t outcome, const char *note);
evtest_rc money_invoices_bench_mark(uint32_t invoice, const char *note);
evtest_rc bench_pay(uint32_t invoice, uint8_t paid_by, uint32_t reference, const char *note);
evtest_rc money_invoices_bench_text(uint32_t invoice, uint8_t field, const char *text);
evtest_rc bench_reject(uint32_t invoice);
uint32_t bench_invoice(uint32_t seed, int32_t issued_day, int32_t due_day);
uint32_t bench_invoice_worded(uint32_t seed, const invoices_reading_set *reading, const bench_words *words);
void bench_direct_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const bench_tail *tail);
void bench_direct_files(uint32_t count);

void bench_fill_reading(invoices_reading_set *reading, const bench_words *words);
void bench_fill_correction(invoices_corrected *correction, const bench_words *words);
bench_tail bench_reading_tail(const bench_words *words);
bench_tail bench_correction_tail(const bench_words *words);

#endif
