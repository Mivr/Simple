#ifndef SYSTEMS_MONEY_INVOICES_CATALOG_INVOICES_FACTS_H
#define SYSTEMS_MONEY_INVOICES_CATALOG_INVOICES_FACTS_H

#include <stddef.h>
#include <stdint.h>
#include "systems/money/invoices/catalog/invoices_limits.h"

typedef struct invoices_file_added {
    uint32_t invoice;
    uint32_t size;
    int64_t modified_utc;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    uint16_t path_len;
    uint16_t drive_id_len;
    uint8_t mime;
    uint8_t text_missing;
    uint8_t reserved[2];
} invoices_file_added;

typedef struct invoices_reading_set {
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
    uint8_t text_missing;
    uint8_t eik_len;
    uint8_t bic_len;
    uint8_t iban_len;
    uint8_t confidence[INVOICES_FIELDS];
    char eik[INVOICES_EIK_MAX];
    char bic[INVOICES_BIC_MAX];
    char iban[INVOICES_IBAN_MAX];
    uint8_t reserved[6];
} invoices_reading_set;

typedef struct invoices_corrected {
    uint32_t invoice;
    uint32_t person;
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
    uint8_t text_missing;
    uint8_t eik_len;
    uint8_t bic_len;
    char eik[INVOICES_EIK_MAX];
    char bic[INVOICES_BIC_MAX];
    char iban[INVOICES_IBAN_MAX];
    uint8_t iban_len;
    uint8_t reserved[5];
} invoices_corrected;

typedef struct invoices_text_set {
    uint32_t invoice;
    uint16_t text_bytes;
    uint8_t field;
    uint8_t reserved;
} invoices_text_set;

typedef struct invoices_marked {
    uint32_t invoice;
    uint32_t person;
    uint16_t note_len;
    uint8_t text_missing;
    uint8_t reserved[5];
} invoices_marked;

typedef struct invoices_payment_set {
    uint32_t invoice;
    uint32_t reference;
    uint32_t person;
    uint16_t note_len;
    uint8_t paid_by;
    uint8_t text_missing;
} invoices_payment_set;

typedef struct invoices_rejected {
    uint32_t invoice;
    uint32_t reference;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t reserved;
} invoices_rejected;

_Static_assert(sizeof(invoices_file_added) == 40, "invoices_file_added is 40 bytes");
_Static_assert(sizeof(invoices_reading_set) == 128, "invoices_reading_set is 128 bytes");
_Static_assert(sizeof(invoices_corrected) == 112, "invoices_corrected is 112 bytes");
_Static_assert(sizeof(invoices_text_set) == 8, "invoices_text_set is 8 bytes");
_Static_assert(sizeof(invoices_marked) == 16, "invoices_marked is 16 bytes");
_Static_assert(sizeof(invoices_payment_set) == 16, "invoices_payment_set is 16 bytes");
_Static_assert(sizeof(invoices_rejected) == 16, "invoices_rejected is 16 bytes");

#endif
