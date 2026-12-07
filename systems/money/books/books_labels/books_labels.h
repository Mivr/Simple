#ifndef SYSTEMS_MONEY_BOOKS_BOOKS_LABELS_BOOKS_LABELS_H
#define SYSTEMS_MONEY_BOOKS_BOOKS_LABELS_BOOKS_LABELS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    BOOKS_LABELS_REPORT_BOTH = 0,
    BOOKS_LABELS_REPORT_PAYMENTS = 1,
    BOOKS_LABELS_REPORT_VAT = 2,
    BOOKS_LABELS_HELD_MAX = 4
};

typedef struct books_labels_keys {
    uint8_t label;
    uint8_t number;
    uint8_t name;
    uint8_t date;
    uint8_t note;
} books_labels_keys;

typedef struct books_labels_report {
    uint32_t file;
    uint32_t to_check;
    uint32_t first_z;
    uint32_t last_z;
    uint32_t z_count;
    bool zsum;
    bool checked;
    bool lev;
} books_labels_report;

typedef struct books_labels_held {
    const books_labels_report *reports;
    size_t count;
    uint8_t kind;
    bool waived;
} books_labels_held;

typedef struct books_labels_waiver {
    const money_venue_venue *venue;
    core_str_t subject_label;
    core_str_t note;
    uint32_t subject;
    uint32_t person;
    int64_t day;
    bool of_account;
    uint8_t report;
} books_labels_waiver;

void books_labels_put_account(rows *builder, books_labels_keys keys, core_str_t label, uint32_t account);
void books_labels_put_account_held(rows *builder, books_labels_keys keys, core_str_t label, uint32_t account);
void books_labels_put_device(rows *builder, books_labels_keys keys, core_str_t label, uint32_t device);
void books_labels_put_person(rows *builder, books_labels_keys keys, const money_venue_venue *venue, uint32_t person);
const char *books_labels_vendor_word(uint8_t vendor);
const char *books_labels_register_word(uint8_t register_kind);
const char *books_labels_kind_word(uint8_t kind);
core_str_t books_labels_invoice_kind_word(uint8_t kind);
void books_labels_put_rate(rows *builder, uint8_t key, uint16_t rate);
void books_labels_put_held(rows *builder, books_labels_keys keys, const books_labels_held *held);
void books_labels_put_waiver(rows *builder, books_labels_keys keys, const books_labels_waiver *waiver);

#endif
