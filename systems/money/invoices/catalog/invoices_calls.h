#ifndef SYSTEMS_MONEY_INVOICES_CATALOG_INVOICES_CALLS_H
#define SYSTEMS_MONEY_INVOICES_CATALOG_INVOICES_CALLS_H

#include <stddef.h>
#include <stdint.h>
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/money/invoices/catalog/invoices_limits.h"

typedef struct invoices_submit_file {
    call_request call;
    int64_t modified_utc;
    uint32_t size;
    uint16_t path_len;
    uint16_t drive_id_len;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    uint8_t mime;
    uint8_t reserved[7];
} invoices_submit_file;

typedef struct invoices_submit_reading {
    call_request call;
    uint32_t invoice;
    int32_t issued_day;
    int32_t tax_day;
    int32_t due_day;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint16_t currency;
    uint16_t review;
    uint16_t supplier_len;
    uint16_t number_len;
    uint16_t vat_no_len;
    uint16_t note_len;
    uint8_t outcome;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t eik_len;
    uint8_t bic_len;
    uint8_t iban_len;
    uint8_t reserved;
    uint8_t confidence[INVOICES_FIELDS];
    char eik[INVOICES_EIK_MAX];
    char bic[INVOICES_BIC_MAX];
    char iban[INVOICES_IBAN_MAX];
    uint8_t reserved_tail[6];
} invoices_submit_reading;

typedef struct invoices_correct {
    call_request call;
    uint32_t invoice;
    int32_t issued_day;
    int32_t tax_day;
    int32_t due_day;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint16_t fields;
    uint16_t currency;
    uint16_t supplier_len;
    uint16_t number_len;
    uint16_t vat_no_len;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t eik_len;
    uint8_t bic_len;
    uint8_t iban_len;
    char eik[INVOICES_EIK_MAX];
    char bic[INVOICES_BIC_MAX];
    char iban[INVOICES_IBAN_MAX];
    uint8_t reserved[2];
} invoices_correct;

typedef struct invoices_link_payment {
    call_request call;
    uint32_t invoice;
    uint32_t entry;
    uint16_t note_len;
    uint8_t paid_by;
    uint8_t reserved[5];
} invoices_link_payment;

typedef struct invoices_unlink_payment {
    call_request call;
    uint32_t invoice;
    uint32_t reserved;
} invoices_unlink_payment;

typedef struct invoices_mark_not_invoice {
    call_request call;
    uint32_t invoice;
    uint16_t note_len;
    uint8_t reserved[2];
} invoices_mark_not_invoice;

typedef struct invoices_set_payment {
    uint32_t invoice;
    uint32_t reference;
    uint32_t person;
    uint16_t note_len;
    uint8_t paid_by;
    uint8_t reserved;
} invoices_set_payment;

typedef struct invoices_answered_files {
    call_request call;
    uint32_t invoice;
    uint32_t offset;
    uint16_t text_bytes;
    uint16_t path_len;
    uint16_t drive_id_len;
    uint8_t outcome;
    uint8_t result;
    uint8_t refusal;
    uint8_t include_unreadable;
    uint8_t reading_state;
    uint8_t flags;
    uint8_t reserved[4];
} invoices_answered_files;

typedef struct invoices_answered_list {
    call_request call;
    int32_t from_day;
    int32_t to_day;
    uint32_t invoice;
    uint32_t entry;
    uint32_t request;
    uint32_t offset;
    uint16_t given;
    uint16_t text_bytes;
    uint16_t supplier_bytes;
    uint8_t outcome;
    uint8_t result;
    uint8_t refusal;
    uint8_t status;
    uint8_t by_md5;
    uint8_t flags;
    uint8_t pay_before;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    uint8_t reserved[3];
} invoices_answered_list;

typedef struct invoices_raise_refused {
    uint8_t subject[INVOICES_SUBJECT_BYTES];
    uint16_t kind;
    uint8_t reserved[6];
} invoices_raise_refused;

_Static_assert(sizeof(invoices_submit_file) == 72, "invoices_submit_file is 72 bytes");
_Static_assert(sizeof(invoices_submit_reading) == 160, "invoices_submit_reading is 160 bytes");
_Static_assert(sizeof(invoices_correct) == 136, "invoices_correct is 136 bytes");
_Static_assert(sizeof(invoices_link_payment) == 48, "invoices_link_payment is 48 bytes");
_Static_assert(sizeof(invoices_unlink_payment) == 40, "invoices_unlink_payment is 40 bytes");
_Static_assert(sizeof(invoices_mark_not_invoice) == 40, "invoices_mark_not_invoice is 40 bytes");
_Static_assert(sizeof(invoices_set_payment) == 16, "invoices_set_payment is 16 bytes");
_Static_assert(sizeof(invoices_answered_files) == 56, "invoices_answered_files is 56 bytes");
_Static_assert(sizeof(invoices_answered_list) == 88, "invoices_answered_list is 88 bytes");
_Static_assert(sizeof(invoices_raise_refused) == 24, "invoices_raise_refused is 24 bytes");

#endif
