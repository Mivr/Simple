#ifndef TOOLS_CONVERT_BOOKS_OLD_OLD_INVOICES_H
#define TOOLS_CONVERT_BOOKS_OLD_OLD_INVOICES_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_INVOICES_VERSION = 1,
    OLD_INVOICES_CHECKSUM_BYTES = 16,
    OLD_INVOICES_FIELDS = 16,
    OLD_INVOICES_PATH_MAX = 255,
    OLD_INVOICES_DRIVE_ID_MAX = 64,
    OLD_INVOICES_SUPPLIER_MAX = 120,
    OLD_INVOICES_NUMBER_MAX = 32,
    OLD_INVOICES_VAT_NO_MAX = 14,
    OLD_INVOICES_NOTE_MAX = 160,
    OLD_INVOICES_EIK_MAX = 13,
    OLD_INVOICES_BIC_MAX = 11,
    OLD_INVOICES_IBAN_MAX = 34,
    OLD_INVOICES_VERDICT_NOT_INVOICE = 2,
    OLD_INVOICES_PAID_ELSEWHERE = 3
};

enum {
    OLD_INVOICES_ADD_FILE = 0x0E00,
    OLD_INVOICES_SET_PAYMENT = 0x0E05,
    OLD_INVOICES_FILE_ADDED = 0x0E40,
    OLD_INVOICES_READING_SET = 0x0E41,
    OLD_INVOICES_CORRECTED = 0x0E42,
    OLD_INVOICES_TEXT_SET = 0x0E43,
    OLD_INVOICES_MARKED = 0x0E44,
    OLD_INVOICES_PAYMENT_SET = 0x0E45,
    OLD_INVOICES_REJECTED = 0x0E46
};

enum {
    OLD_INVOICES_FIELD_SUPPLIER = 1,
    OLD_INVOICES_FIELD_EIK = 2,
    OLD_INVOICES_FIELD_VAT_NO = 3,
    OLD_INVOICES_FIELD_IBAN = 4,
    OLD_INVOICES_FIELD_BIC = 5,
    OLD_INVOICES_FIELD_NUMBER = 6,
    OLD_INVOICES_FIELD_PATH = 17,
    OLD_INVOICES_FIELD_DRIVE_ID = 18,
    OLD_INVOICES_FIELD_READER_NOTE = 19,
    OLD_INVOICES_FIELD_PERSON_NOTE = 20
};

typedef struct old_invoices_file_t {
    uint32_t invoice;
    uint32_t size;
    int64_t seen_utc;
    int64_t modified_utc;
    uint8_t checksum[OLD_INVOICES_CHECKSUM_BYTES];
    uint8_t mime;
    uint8_t path_len;
    uint8_t drive_id_len;
    uint8_t reserved[29];
} old_invoices_file_t;

typedef struct old_invoices_reading_t {
    uint32_t invoice;
    int32_t issued_day;
    int32_t tax_day;
    int32_t due_day;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint16_t currency;
    uint8_t outcome;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint16_t fields;
    uint16_t codes;
    uint8_t supplier_len;
    uint8_t number_len;
    uint8_t vat_no_len;
    uint8_t note_len;
    uint16_t review;
    uint32_t person;
    uint8_t confidence[OLD_INVOICES_FIELDS];
    int64_t decided_utc;
} old_invoices_reading_t;

typedef struct old_invoices_mark_t {
    uint32_t invoice;
    uint32_t person;
    int64_t decided_utc;
    uint8_t verdict;
    uint8_t note_len;
    uint8_t reserved[6];
} old_invoices_mark_t;

typedef struct old_invoices_payment_t {
    uint32_t invoice;
    uint32_t reference;
    uint32_t person;
    uint8_t paid_by;
    uint8_t note_len;
    uint8_t reserved[2];
    int64_t decided_utc;
} old_invoices_payment_t;

typedef struct old_invoices_rejected_t {
    uint32_t invoice;
    uint32_t reference;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t reserved;
} old_invoices_rejected_t;

_Static_assert(sizeof(old_invoices_file_t) == 72, "the file payloads are 72 bytes");
_Static_assert(offsetof(old_invoices_file_t, mime) == 40, "the mime is at 40");
_Static_assert(sizeof(old_invoices_reading_t) == 72, "the reading payloads are 72 bytes");
_Static_assert(offsetof(old_invoices_reading_t, fields) == 34, "the fields mask is at 34");
_Static_assert(offsetof(old_invoices_reading_t, codes) == 36, "the codes mask is at 36");
_Static_assert(offsetof(old_invoices_reading_t, person) == 44, "the person is at 44");
_Static_assert(offsetof(old_invoices_reading_t, decided_utc) == 64, "the time is at 64");
_Static_assert(sizeof(old_invoices_mark_t) == 24, "the mark payloads are 24 bytes");
_Static_assert(sizeof(old_invoices_payment_t) == 24, "the payment payloads are 24 bytes");
_Static_assert(sizeof(old_invoices_rejected_t) == 16, "the rejection payloads are 16 bytes");

#endif
