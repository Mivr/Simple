#ifndef SYSTEMS_MONEY_BOOKS_CATALOG_BOOKS_FACTS_H
#define SYSTEMS_MONEY_BOOKS_CATALOG_BOOKS_FACTS_H

#include <stddef.h>
#include <stdint.h>
#include "systems/money/books/catalog/books_limits.h"

typedef struct books_month_figures {
    int64_t bank_net_cents;
    int64_t cash_net_cents;
    int64_t invoices_euro_cents;
    int64_t receipts_cents;
    int64_t fiscal_cents;
    int64_t undocumented_cents;
    int64_t shift_pay_cents;
} books_month_figures;

typedef struct books_bankbook_account_set {
    uint8_t account;
    uint8_t kind;
    uint16_t currency;
    int32_t opened_day;
    int32_t closed_day;
    uint8_t iban_len;
    uint8_t label_len;
    uint16_t reserved;
    char iban[BOOKS_IBAN_MAX];
    char label[BOOKS_LABEL_MAX];
    uint8_t reserved2[2];
} books_bankbook_account_set;

typedef struct books_bankbook_statement_set {
    uint16_t statement;
    uint8_t account;
    uint8_t source;
    int32_t from_day;
    int32_t to_day;
    uint32_t file;
    int64_t opening_cents;
    int64_t closing_cents;
    uint32_t n_lines;
    uint32_t source_file;
    uint8_t checksum[BOOKS_CHECKSUM_BYTES];
    uint8_t void_reason;
    uint8_t reserved[7];
} books_bankbook_statement_set;

typedef struct books_bankbook_line_set {
    uint32_t line;
    uint16_t statement;
    uint8_t account;
    uint8_t kind;
    int32_t booked_day;
    int32_t value_day;
    int64_t amount_cents;
    int64_t balance_cents;
    uint8_t bank_ref[BOOKS_REF_BYTES];
    uint16_t rows;
    uint8_t flags;
    uint8_t name_len;
    uint8_t reference_len;
    uint8_t party_account_len;
    uint16_t seq;
    uint16_t subtype;
    uint8_t void_reason;
    uint8_t text_missing;
    uint8_t reserved[12];
} books_bankbook_line_set;

typedef struct books_bankbook_text_set {
    uint32_t line;
    uint8_t field;
    uint8_t reserved;
    uint16_t text_bytes;
} books_bankbook_text_set;

typedef struct books_bankbook_rejected {
    uint32_t subject;
    int32_t day;
    uint16_t request;
    uint8_t reason;
    uint8_t field;
    uint32_t reserved;
} books_bankbook_rejected;

typedef struct books_bankbook_voided {
    uint32_t target;
    uint8_t what;
    uint8_t reason;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
} books_bankbook_voided;

typedef struct books_recon_member_added {
    uint32_t match;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t note_len;
    uint32_t ref;
    uint32_t person;
    int32_t night;
    uint32_t payee;
    int64_t amount_cents;
    uint8_t text_missing;
    uint8_t reserved[7];
} books_recon_member_added;

typedef struct books_recon_dissolved {
    uint32_t match;
    uint32_t person;
    uint8_t reason_len;
    uint8_t text_missing;
    uint8_t reserved[6];
} books_recon_dissolved;

typedef struct books_recon_text_set {
    uint32_t match;
    uint8_t field;
    uint8_t reserved;
    uint16_t text_bytes;
} books_recon_text_set;

typedef struct books_recon_rejected {
    uint32_t match;
    uint32_t ref;
    uint16_t request;
    uint8_t reason;
    uint8_t kind;
    uint32_t reserved;
} books_recon_rejected;

typedef struct books_fiscal_device_set {
    uint8_t device;
    uint8_t register_kind;
    uint16_t pos_register;
    int32_t from_day;
    int32_t to_day;
    uint8_t serial_len;
    uint8_t memory_len;
    uint8_t label_len;
    uint8_t vendor;
    char serial[BOOKS_SERIAL_MAX];
    char memory[BOOKS_MEMORY_MAX];
    char label[BOOKS_DEVICE_LABEL_MAX];
    uint8_t mirror;
    uint8_t reserved[7];
} books_fiscal_device_set;

typedef struct books_fiscal_report_set {
    uint8_t device;
    uint8_t kind;
    uint16_t currency;
    int32_t month_day;
    uint32_t file;
    uint32_t first_z;
    uint32_t last_z;
    uint8_t flags;
    uint8_t review;
    uint8_t source;
    uint8_t z_count;
    int64_t amounts[BOOKS_AMOUNTS];
    uint16_t rates[BOOKS_RATES];
} books_fiscal_report_set;

typedef struct books_fiscal_rejected {
    int32_t month_day;
    uint16_t request;
    uint8_t device;
    uint8_t kind;
    uint8_t reason;
    uint8_t source;
    uint8_t reserved[6];
} books_fiscal_rejected;

typedef struct books_monthend_marked {
    int32_t month_day;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint32_t person;
    uint32_t reserved2;
    char note[BOOKS_MARK_NOTE_MAX];
} books_monthend_marked;

typedef struct books_monthend_closed {
    int32_t month_day;
    uint32_t person;
    books_month_figures figures;
} books_monthend_closed;

typedef struct books_monthend_reopened {
    int32_t month_day;
    uint32_t person;
    char note[BOOKS_REOPEN_NOTE_MAX];
} books_monthend_reopened;

typedef struct books_monthend_class_set {
    char eik[BOOKS_EIK_MAX];
    uint8_t supplier_class;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
} books_monthend_class_set;

typedef struct books_monthend_rejected {
    int32_t month_day;
    uint16_t request;
    uint8_t reason;
    uint8_t item;
    uint8_t reserved[8];
} books_monthend_rejected;

_Static_assert(sizeof(books_month_figures) == 56, "books_month_figures is 56 bytes");
_Static_assert(sizeof(books_bankbook_account_set) == 72, "books_bankbook_account_set is 72 bytes");
_Static_assert(sizeof(books_bankbook_statement_set) == 64, "books_bankbook_statement_set is 64 bytes");
_Static_assert(sizeof(books_bankbook_line_set) == 72, "books_bankbook_line_set is 72 bytes");
_Static_assert(sizeof(books_bankbook_text_set) == 8, "books_bankbook_text_set is 8 bytes");
_Static_assert(sizeof(books_bankbook_rejected) == 16, "books_bankbook_rejected is 16 bytes");
_Static_assert(sizeof(books_bankbook_voided) == 16, "books_bankbook_voided is 16 bytes");
_Static_assert(sizeof(books_recon_member_added) == 40, "books_recon_member_added is 40 bytes");
_Static_assert(sizeof(books_recon_dissolved) == 16, "books_recon_dissolved is 16 bytes");
_Static_assert(sizeof(books_recon_text_set) == 8, "books_recon_text_set is 8 bytes");
_Static_assert(sizeof(books_recon_rejected) == 16, "books_recon_rejected is 16 bytes");
_Static_assert(sizeof(books_fiscal_device_set) == 72, "books_fiscal_device_set is 72 bytes");
_Static_assert(sizeof(books_fiscal_report_set) == 72, "books_fiscal_report_set is 72 bytes");
_Static_assert(sizeof(books_fiscal_rejected) == 16, "books_fiscal_rejected is 16 bytes");
_Static_assert(sizeof(books_monthend_marked) == 64, "books_monthend_marked is 64 bytes");
_Static_assert(sizeof(books_monthend_closed) == 64, "books_monthend_closed is 64 bytes");
_Static_assert(sizeof(books_monthend_reopened) == 64, "books_monthend_reopened is 64 bytes");
_Static_assert(sizeof(books_monthend_class_set) == 24, "books_monthend_class_set is 24 bytes");
_Static_assert(sizeof(books_monthend_rejected) == 16, "books_monthend_rejected is 16 bytes");

#endif
