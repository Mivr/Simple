#ifndef SYSTEMS_MONEY_BOOKS_CATALOG_BOOKS_CALLS_H
#define SYSTEMS_MONEY_BOOKS_CATALOG_BOOKS_CALLS_H

#include <stddef.h>
#include <stdint.h>
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/money/books/catalog/books_limits.h"

typedef struct {
    call_request call;
    uint8_t account;
    uint8_t kind;
    uint16_t currency;
    int32_t opened_day;
    int32_t closed_day;
    uint8_t given;
    uint8_t iban_len;
    uint8_t label_len;
    uint8_t reserved;
    char iban[BOOKS_IBAN_MAX];
    char label[BOOKS_LABEL_MAX];
    uint8_t reserved2[2];
} books_set_account;

typedef struct {
    call_request call;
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
} books_submit_statement;

typedef struct {
    int32_t booked_day;
    int32_t value_day;
    int64_t amount_cents;
    int64_t balance_cents;
    uint8_t bank_ref[BOOKS_REF_BYTES];
    uint16_t rows;
    uint16_t seq;
    uint16_t subtype;
    uint8_t kind;
    uint8_t flags;
    uint8_t name_len;
    uint8_t reference_len;
    uint8_t party_account_len;
    uint8_t reserved[5];
    char name[BOOKS_NAME_MAX];
    char reference[BOOKS_REFERENCE_MAX];
    char party_account[BOOKS_PARTY_ACCOUNT_MAX];
    uint8_t reserved2[6];
} books_line_put;

typedef struct {
    call_request call;
    uint16_t statement;
    uint8_t account;
    uint8_t line_count;
    uint32_t reserved;
} books_submit_lines;

typedef struct {
    call_request call;
    int32_t from_day;
    int32_t to_day;
    uint32_t offset;
    uint8_t account;
    uint8_t source;
    uint8_t month_given;
    uint8_t reserved;
} books_suggest;

typedef struct {
    call_request call;
    int32_t month_day;
    uint8_t account;
    uint8_t reserved[3];
} books_apply_suggestions;

typedef struct {
    int64_t amount_cents;
    uint32_t ref;
    uint8_t kind;
    uint8_t amount_given;
    uint8_t reserved[2];
} books_match_member;

typedef struct {
    call_request call;
    int64_t reason_cents;
    int32_t night;
    uint32_t payee;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t each;
    uint8_t member_count;
    uint8_t note_len;
    uint8_t reason_cents_given;
    uint8_t reserved[2];
    char note[BOOKS_NOTE_MAX];
} books_match;

typedef struct {
    call_request call;
    uint32_t match;
    uint16_t why_len;
    uint16_t reserved;
} books_unmatch;

typedef struct {
    call_request call;
    uint32_t id;
    uint8_t what;
    uint8_t reason;
    uint16_t reserved;
} books_void;

typedef struct {
    call_request call;
    int32_t month_day;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint8_t note_len;
    uint8_t reserved[7];
    char note[BOOKS_MARK_NOTE_MAX];
} books_monthend_confirm;

typedef struct {
    call_request call;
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
    uint8_t given;
    uint8_t reserved[6];
} books_monthend_set_device;

typedef struct {
    call_request call;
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
    uint16_t figures_given;
    uint8_t reserved[6];
} books_monthend_submit_fiscal_report;

typedef struct {
    call_request call;
    char eik[BOOKS_EIK_MAX];
    uint8_t supplier_class;
    uint8_t eik_len;
    uint8_t reserved;
} books_monthend_set_supplier_class;

typedef struct {
    call_request call;
    int32_t month_day;
    uint32_t reserved;
} books_monthend_close;

typedef struct {
    call_request call;
    int32_t month_day;
    uint8_t reason_len;
    uint8_t reserved[3];
    char reason[BOOKS_REOPEN_NOTE_MAX];
} books_monthend_reopen;

typedef struct {
    call_request call;
    int32_t from_day;
    int32_t to_day;
    uint32_t offset;
    uint32_t subject;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t account;
    uint8_t source;
    uint8_t status;
    uint8_t month_given;
    uint8_t added;
    uint8_t reserved[7];
} books_answered_lines;

typedef struct {
    int64_t amount_cents;
    int32_t booked_day;
    uint32_t line;
    uint8_t outcome;
    uint8_t reason;
    uint8_t stopped_field;
    uint8_t stopped_reason;
    uint8_t reserved[4];
} books_line_result;

typedef struct {
    call_request call;
    uint16_t statement;
    uint8_t account;
    uint8_t line_count;
    uint8_t outcome;
    uint8_t reserved[3];
} books_answered_batch;

typedef struct {
    call_request call;
    int64_t money_cents;
    int64_t explained_cents;
    int64_t amount_cents;
    int32_t from_day;
    int32_t to_day;
    uint32_t offset;
    uint32_t match;
    uint32_t item;
    uint32_t count;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t refusal;
    uint8_t item_kind;
    uint8_t account;
    uint8_t source;
    uint8_t month_given;
    uint8_t what;
    uint8_t reserved[6];
} books_answered_match;

typedef struct {
    call_request call;
    int32_t month_day;
    int32_t ready_day;
    uint32_t reopens;
    uint16_t not_ready;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint8_t supplier_class;
    uint8_t refusal;
    uint8_t reserved[8];
} books_answered_status;

typedef struct {
    call_request call;
    int32_t month_day;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t view;
    uint8_t month_given;
    uint8_t reserved[6];
} books_answered_pnl;

typedef struct {
    call_request call;
    int32_t month_day;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    uint8_t refusal;
    uint8_t month_given;
    uint8_t added;
    uint8_t reserved[2];
} books_answered_devices;

typedef struct {
    call_request call;
    int32_t month_day;
    uint32_t offset;
    uint16_t text_bytes;
    uint8_t outcome;
    uint8_t reason;
    uint8_t part;
    uint8_t reserved[3];
} books_answered_export;

typedef struct {
    uint8_t subject[BOOKS_SUBJECT_BYTES];
    uint16_t kind;
    uint8_t reserved[6];
} books_raise_refused;

_Static_assert(sizeof(books_set_account) == 104, "books_set_account is 104 bytes");
_Static_assert(sizeof(books_submit_statement) == 88, "books_submit_statement is 88 bytes");
_Static_assert(sizeof(books_line_put) == 376, "books_line_put is 376 bytes");
_Static_assert(sizeof(books_submit_lines) == 40, "books_submit_lines is 40 bytes");
_Static_assert(sizeof(books_suggest) == 48, "books_suggest is 48 bytes");
_Static_assert(sizeof(books_apply_suggestions) == 40, "books_apply_suggestions is 40 bytes");
_Static_assert(sizeof(books_match_member) == 16, "books_match_member is 16 bytes");
_Static_assert(sizeof(books_match) == 216, "books_match is 216 bytes");
_Static_assert(sizeof(books_unmatch) == 40, "books_unmatch is 40 bytes");
_Static_assert(sizeof(books_void) == 40, "books_void is 40 bytes");
_Static_assert(sizeof(books_monthend_confirm) == 96, "books_monthend_confirm is 96 bytes");
_Static_assert(sizeof(books_monthend_set_device) == 104, "books_monthend_set_device is 104 bytes");
_Static_assert(sizeof(books_monthend_submit_fiscal_report) == 112, "books_monthend_submit_fiscal_report is 112 bytes");
_Static_assert(sizeof(books_monthend_set_supplier_class) == 48, "books_monthend_set_supplier_class is 48 bytes");
_Static_assert(sizeof(books_monthend_close) == 40, "books_monthend_close is 40 bytes");
_Static_assert(sizeof(books_monthend_reopen) == 96, "books_monthend_reopen is 96 bytes");
_Static_assert(sizeof(books_answered_lines) == 64, "books_answered_lines is 64 bytes");
_Static_assert(sizeof(books_line_result) == 24, "books_line_result is 24 bytes");
_Static_assert(sizeof(books_answered_batch) == 40, "books_answered_batch is 40 bytes");
_Static_assert(sizeof(books_answered_match) == 96, "books_answered_match is 96 bytes");
_Static_assert(sizeof(books_answered_status) == 64, "books_answered_status is 64 bytes");
_Static_assert(sizeof(books_answered_pnl) == 48, "books_answered_pnl is 48 bytes");
_Static_assert(sizeof(books_answered_devices) == 48, "books_answered_devices is 48 bytes");
_Static_assert(sizeof(books_answered_export) == 48, "books_answered_export is 48 bytes");
_Static_assert(sizeof(books_raise_refused) == 24, "books_raise_refused is 24 bytes");

#endif
