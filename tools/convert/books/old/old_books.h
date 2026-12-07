#ifndef TOOLS_CONVERT_BOOKS_OLD_OLD_BOOKS_H
#define TOOLS_CONVERT_BOOKS_OLD_OLD_BOOKS_H

#include <stddef.h>
#include <stdint.h>

enum {
    OLD_BOOKS_VERSION = 1,
    OLD_BANKBOOK_IBAN_MAX = 34,
    OLD_BANKBOOK_LABEL_MAX = 20,
    OLD_BANKBOOK_REF_BYTES = 16,
    OLD_BANKBOOK_CHECKSUM_BYTES = 16,
    OLD_BANKBOOK_NAME_MAX = 140,
    OLD_BANKBOOK_REFERENCE_MAX = 140,
    OLD_BANKBOOK_PARTY_ACCOUNT_MAX = 34,
    OLD_BANKBOOK_TEXT_NAME = 1,
    OLD_BANKBOOK_TEXT_REFERENCE = 2,
    OLD_BANKBOOK_TEXT_PARTY_ACCOUNT = 3,
    OLD_RECON_NOTE_MAX = 160,
    OLD_RECON_TEXT_NOTE = 1,
    OLD_RECON_TEXT_DISSOLVE = 2,
    OLD_FISCAL_SERIAL_MAX = 16,
    OLD_FISCAL_MEMORY_MAX = 16,
    OLD_FISCAL_LABEL_MAX = 16,
    OLD_FISCAL_AMOUNTS = 5,
    OLD_FISCAL_RATES = 4,
    OLD_MONTHEND_NOTE_BYTES = 48,
    OLD_MONTHEND_REOPEN_NOTE_BYTES = 56,
    OLD_MONTHEND_EIK_BYTES = 13
};

enum {
    OLD_BANKBOOK_PUT_ACCOUNT = 0x1000,
    OLD_BANKBOOK_PUT_STATEMENT = 0x1001,
    OLD_BANKBOOK_PUT_LINE = 0x1002,
    OLD_BANKBOOK_PUT_TEXT = 0x1003,
    OLD_BANKBOOK_VOID = 0x1004,
    OLD_BANKBOOK_ACCOUNT_SET = 0x1040,
    OLD_BANKBOOK_STATEMENT_SET = 0x1041,
    OLD_BANKBOOK_LINE_SET = 0x1042,
    OLD_BANKBOOK_TEXT_SET = 0x1043,
    OLD_BANKBOOK_REJECTED = 0x1044,
    OLD_BANKBOOK_VOIDED = 0x1045
};

enum {
    OLD_RECON_ADD_MEMBER = 0x1010,
    OLD_RECON_DISSOLVE = 0x1011,
    OLD_RECON_PUT_TEXT = 0x1012,
    OLD_RECON_MEMBER_ADDED = 0x1050,
    OLD_RECON_DISSOLVED = 0x1051,
    OLD_RECON_TEXT_SET = 0x1052,
    OLD_RECON_REJECTED = 0x1053
};

enum {
    OLD_FISCAL_PUT_DEVICE = 0x1020,
    OLD_FISCAL_PUT_REPORT = 0x1021,
    OLD_FISCAL_DEVICE_SET = 0x1060,
    OLD_FISCAL_REPORT_SET = 0x1061,
    OLD_FISCAL_REJECTED = 0x1062
};

enum {
    OLD_MONTHEND_MARK = 0x1030,
    OLD_MONTHEND_CLOSE = 0x1031,
    OLD_MONTHEND_REOPEN = 0x1032,
    OLD_MONTHEND_PUT_CLASS = 0x1033,
    OLD_MONTHEND_MARKED = 0x1070,
    OLD_MONTHEND_CLOSED = 0x1071,
    OLD_MONTHEND_REOPENED = 0x1072,
    OLD_MONTHEND_CLASS_SET = 0x1073,
    OLD_MONTHEND_REJECTED = 0x1074
};

typedef struct old_bankbook_account_t {
    uint8_t account;
    uint8_t kind;
    uint16_t currency;
    int32_t opened_day;
    int32_t closed_day;
    uint8_t iban_len;
    uint8_t label_len;
    uint16_t reserved;
    char iban[OLD_BANKBOOK_IBAN_MAX];
    char label[OLD_BANKBOOK_LABEL_MAX];
    uint8_t reserved2[2];
} old_bankbook_account_t;

typedef struct old_bankbook_statement_t {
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
    uint8_t checksum[OLD_BANKBOOK_CHECKSUM_BYTES];
    uint8_t void_reason;
    uint8_t reserved[7];
} old_bankbook_statement_t;

typedef struct old_bankbook_line_t {
    uint32_t line;
    uint16_t statement;
    uint8_t account;
    uint8_t kind;
    int32_t booked_day;
    int32_t value_day;
    int64_t amount_cents;
    int64_t balance_cents;
    uint8_t bank_ref[OLD_BANKBOOK_REF_BYTES];
    uint16_t rows;
    uint8_t flags;
    uint8_t name_len;
    uint8_t reference_len;
    uint8_t party_account_len;
    uint16_t seq;
    uint16_t subtype;
    uint8_t void_reason;
    uint8_t reserved[13];
} old_bankbook_line_t;

typedef struct old_bankbook_void_t {
    uint32_t target;
    uint8_t what;
    uint8_t reason;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
    int64_t decided_utc;
} old_bankbook_void_t;

typedef struct old_bankbook_rejected_t {
    uint32_t subject;
    int32_t day;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t reserved;
} old_bankbook_rejected_t;

typedef struct old_recon_member_t {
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
    int64_t decided_utc;
    uint8_t reserved[32];
} old_recon_member_t;

typedef struct old_recon_dissolve_t {
    uint32_t match;
    uint32_t person;
    int64_t decided_utc;
    uint8_t reason_len;
    uint8_t reserved[7];
} old_recon_dissolve_t;

typedef struct old_recon_rejected_t {
    uint32_t match;
    uint32_t ref;
    uint16_t command;
    uint8_t reason;
    uint8_t kind;
    uint32_t reserved;
} old_recon_rejected_t;

typedef struct old_fiscal_device_t {
    uint8_t device;
    uint8_t register_kind;
    uint16_t pos_register;
    int32_t from_day;
    int32_t to_day;
    uint8_t serial_len;
    uint8_t memory_len;
    uint8_t label_len;
    uint8_t vendor;
    char serial[OLD_FISCAL_SERIAL_MAX];
    char memory[OLD_FISCAL_MEMORY_MAX];
    char label[OLD_FISCAL_LABEL_MAX];
    uint8_t mirror;
    uint8_t reserved[7];
} old_fiscal_device_t;

typedef struct old_fiscal_report_t {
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
    int64_t amounts[OLD_FISCAL_AMOUNTS];
    uint16_t rates[OLD_FISCAL_RATES];
} old_fiscal_report_t;

typedef struct old_fiscal_rejected_t {
    int32_t month_day;
    uint16_t command;
    uint8_t device;
    uint8_t kind;
    uint8_t reason;
    uint8_t source;
    uint8_t reserved[6];
} old_fiscal_rejected_t;

typedef struct old_monthend_mark_t {
    int32_t month_day;
    uint8_t item;
    uint8_t action;
    uint8_t subject;
    uint8_t report;
    uint32_t person;
    uint32_t reserved2;
    int64_t decided_utc;
    char note[OLD_MONTHEND_NOTE_BYTES];
} old_monthend_mark_t;

typedef struct old_monthend_figures_t {
    int64_t bank_net_cents;
    int64_t cash_net_cents;
    int64_t invoices_euro_cents;
    int64_t receipts_cents;
    int64_t fiscal_cents;
    int64_t undocumented_cents;
    int64_t shift_pay_cents;
} old_monthend_figures_t;

typedef struct old_monthend_close_t {
    int32_t month_day;
    uint32_t person;
    int64_t decided_utc;
    old_monthend_figures_t figures;
} old_monthend_close_t;

typedef struct old_monthend_reopen_t {
    int32_t month_day;
    uint32_t person;
    int64_t decided_utc;
    char note[OLD_MONTHEND_REOPEN_NOTE_BYTES];
} old_monthend_reopen_t;

typedef struct old_monthend_class_t {
    char eik[OLD_MONTHEND_EIK_BYTES];
    uint8_t class_kind;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
} old_monthend_class_t;

typedef struct old_monthend_rejected_t {
    int32_t month_day;
    uint16_t command;
    uint8_t reason;
    uint8_t item;
    uint8_t reserved[8];
} old_monthend_rejected_t;

_Static_assert(sizeof(old_bankbook_account_t) == 72, "the account payloads are 72 bytes");
_Static_assert(sizeof(old_bankbook_statement_t) == 64, "the statement payloads are 64 bytes");
_Static_assert(sizeof(old_bankbook_line_t) == 72, "the line payloads are 72 bytes");
_Static_assert(offsetof(old_bankbook_line_t, void_reason) == 58, "the line void reason is at 58");
_Static_assert(sizeof(old_bankbook_void_t) == 24, "the void payloads are 24 bytes");
_Static_assert(sizeof(old_bankbook_rejected_t) == 16, "the rejection payloads are 16 bytes");
_Static_assert(sizeof(old_recon_member_t) == 72, "the member payloads are 72 bytes");
_Static_assert(offsetof(old_recon_member_t, decided_utc) == 32, "the member time is at 32");
_Static_assert(sizeof(old_recon_dissolve_t) == 24, "the dissolve payloads are 24 bytes");
_Static_assert(sizeof(old_recon_rejected_t) == 16, "the rejection payloads are 16 bytes");
_Static_assert(sizeof(old_fiscal_device_t) == 72, "the device payloads are 72 bytes");
_Static_assert(sizeof(old_fiscal_report_t) == 72, "the report payloads are 72 bytes");
_Static_assert(sizeof(old_fiscal_rejected_t) == 16, "the rejection payloads are 16 bytes");
_Static_assert(sizeof(old_monthend_mark_t) == 72, "the mark payloads are 72 bytes");
_Static_assert(sizeof(old_monthend_close_t) == 72, "the close payloads are 72 bytes");
_Static_assert(sizeof(old_monthend_reopen_t) == 72, "the reopen payloads are 72 bytes");
_Static_assert(sizeof(old_monthend_class_t) == 24, "the class payloads are 24 bytes");
_Static_assert(sizeof(old_monthend_rejected_t) == 16, "the rejection payloads are 16 bytes");

#endif
