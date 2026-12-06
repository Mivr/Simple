#ifndef SYSTEMS_MONEY_SHARED_MONEY_INVOICES_MONEY_INVOICES_H
#define SYSTEMS_MONEY_SHARED_MONEY_INVOICES_MONEY_INVOICES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum {
    MONEY_INVOICES_CAP = INVOICES_ID_MAX,
    MONEY_INVOICES_IBANS_CAP = 1024,
    MONEY_INVOICES_SLOTS = 7,
    MONEY_INVOICES_IBAN_MIN = 15,
    MONEY_INVOICES_CURRENCY_EUR = 978,
    MONEY_INVOICES_CURRENCY_BGN = 975,
    MONEY_INVOICES_POOL_BYTES = 524288,
    MONEY_INVOICES_UTC_OFFSET_S = 7200,
    MONEY_INVOICES_UNPAID_AFTER_DAYS = 14,
    MONEY_INVOICES_NOTIFY_WINDOW_DAYS = 60,
    MONEY_INVOICES_TOTALS_TOLERANCE_CENTS = 2,
    MONEY_INVOICES_TEXT_BYTES = 8,
    MONEY_INVOICES_RECORD_BYTES = 192,
    MONEY_INVOICES_IBAN_BYTES = 36,
    MONEY_INVOICES_SLICE_BYTES = 2134048,
    MONEY_INVOICES_OLD_POOL_BYTES = 1572864,
    MONEY_INVOICES_OLD_STATE_BYTES = 3182624
};

enum {
    MONEY_INVOICES_SLOT_SUPPLIER = 0,
    MONEY_INVOICES_SLOT_VAT_NO = 1,
    MONEY_INVOICES_SLOT_NUMBER = 2,
    MONEY_INVOICES_SLOT_PATH = 3,
    MONEY_INVOICES_SLOT_DRIVE_ID = 4,
    MONEY_INVOICES_SLOT_READER_NOTE = 5,
    MONEY_INVOICES_SLOT_PERSON_NOTE = 6,
    MONEY_INVOICES_NO_SLOT = 0xFF
};

enum {
    MONEY_INVOICES_MISSING_SUPPLIER = 1,
    MONEY_INVOICES_MISSING_VAT_NO = 2,
    MONEY_INVOICES_MISSING_NUMBER = 4,
    MONEY_INVOICES_MISSING_PATH = 8,
    MONEY_INVOICES_MISSING_DRIVE_ID = 16,
    MONEY_INVOICES_MISSING_READER_NOTE = 32,
    MONEY_INVOICES_MISSING_PERSON_NOTE = 64,
    MONEY_INVOICES_MISSING_IBAN = 128
};

enum {
    MONEY_INVOICES_MASK_CODES = 0x001A,
    MONEY_INVOICES_MASK_NUMBERS = 0xFFC0,
    MONEY_INVOICES_MASK_KEY = 0x1863
};

enum {
    MONEY_INVOICES_FIELD_TAX_EVENT = 8,
    MONEY_INVOICES_FIELD_ISSUED = 7,
    MONEY_INVOICES_FIELD_DUE = 9,
    MONEY_INVOICES_FIELD_NET = 10,
    MONEY_INVOICES_FIELD_VAT = 11,
    MONEY_INVOICES_FIELD_GROSS = 12,
    MONEY_INVOICES_FIELD_CURRENCY = 13,
    MONEY_INVOICES_FIELD_METHOD = 14,
    MONEY_INVOICES_FIELD_KIND = 15,
    MONEY_INVOICES_FIELD_PRINTED_PAID = 16
};

enum {
    MONEY_INVOICES_VERDICT_NONE = 0,
    MONEY_INVOICES_VERDICT_INVOICE = 1,
    MONEY_INVOICES_VERDICT_NOT_INVOICE = 2
};

enum {
    MONEY_INVOICES_REQUEST_UNKNOWN = 0,
    MONEY_INVOICES_REQUEST_REQUESTED = 1,
    MONEY_INVOICES_REQUEST_PAID = 2,
    MONEY_INVOICES_REQUEST_CANCELLED = 3
};

enum {
    MONEY_INVOICES_PROBLEM_UNREADABLE = 1,
    MONEY_INVOICES_PROBLEM_REVIEW = 2,
    MONEY_INVOICES_PROBLEM_MISSING = 4,
    MONEY_INVOICES_PROBLEM_EIK_CHECK = 8,
    MONEY_INVOICES_PROBLEM_IBAN_CHECK = 16,
    MONEY_INVOICES_PROBLEM_TOTALS = 32,
    MONEY_INVOICES_PROBLEM_INCOMPLETE = 64,
    MONEY_INVOICES_PROBLEM_TWIN = 128
};

typedef struct money_invoices_text {
    uint32_t offset;
    uint16_t length;
    uint16_t capacity;
} money_invoices_text;

typedef struct money_invoices_record {
    int64_t seen_utc;
    int64_t modified_utc;
    int64_t decided_utc;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    uint32_t size;
    int32_t issued_day;
    int32_t tax_day;
    int32_t due_day;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint32_t paid_ref;
    uint32_t decided_by;
    uint16_t corrected;
    uint16_t currency;
    uint16_t iban;
    uint16_t text_missing;
    uint8_t mime;
    uint8_t reader_state;
    uint8_t verdict;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t paid_by;
    char eik[INVOICES_EIK_MAX];
    char bic[INVOICES_BIC_MAX];
    uint8_t reserved;
    uint8_t confidence[INVOICES_FIELDS];
    uint16_t review;
    uint8_t reserved2[2];
    money_invoices_text text[MONEY_INVOICES_SLOTS];
} money_invoices_record;

typedef struct money_invoices_iban {
    char iban[INVOICES_IBAN_MAX];
    uint8_t length;
    uint8_t reserved;
} money_invoices_iban;

typedef struct money_invoices_slice {
    money_invoices_record records[MONEY_INVOICES_CAP];
    money_invoices_iban ibans[MONEY_INVOICES_IBANS_CAP];
    uint32_t n_records;
    uint32_t n_ibans;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t text_used;
    uint32_t reserved[3];
    unsigned char pool[MONEY_INVOICES_POOL_BYTES];
} money_invoices_slice;

typedef struct money_invoices_state {
    money_invoices_slice invoices;
} money_invoices_state;

typedef struct money_invoices_link {
    uint8_t request_status;
    uint8_t entry_live;
    uint8_t reserved[2];
} money_invoices_link;

typedef struct money_invoices_space {
    uint32_t records_free;
    uint32_t ibans_free;
    uint32_t text_free;
    uint32_t reserved;
} money_invoices_space;

typedef struct money_invoices_page {
    uint32_t *ids;
    size_t capacity;
    size_t skip;
    size_t matched;
} money_invoices_page;

_Static_assert(sizeof(money_invoices_text) == MONEY_INVOICES_TEXT_BYTES, "a text reference is 8 bytes");
_Static_assert(offsetof(money_invoices_record, modified_utc) == 8, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, checksum) == 24, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, size) == 40, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, paid_ref) == 68, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, corrected) == 76, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, mime) == 84, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, eik) == 91, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, bic) == 104, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, confidence) == 116, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, review) == 132, "money_invoices_record has no implicit padding");
_Static_assert(offsetof(money_invoices_record, text) == 136, "the text references follow the old record");
_Static_assert(sizeof(money_invoices_record) == MONEY_INVOICES_RECORD_BYTES, "an invoice record is 192 bytes");
_Static_assert(sizeof(money_invoices_iban) == MONEY_INVOICES_IBAN_BYTES, "an IBAN entry is 36 bytes");
_Static_assert(offsetof(money_invoices_slice, ibans) == 1572864, "money_invoices_slice has no implicit padding");
_Static_assert(offsetof(money_invoices_slice, n_records) == 1609728, "money_invoices_slice has no implicit padding");
_Static_assert(offsetof(money_invoices_slice, pool) == 1609760, "money_invoices_slice has no implicit padding");
_Static_assert(sizeof(money_invoices_slice) == MONEY_INVOICES_SLICE_BYTES, "the invoices slice is 2134048 bytes");
_Static_assert(sizeof(money_invoices_state) == MONEY_INVOICES_SLICE_BYTES, "the module state is the invoices slice");
_Static_assert(sizeof(money_invoices_link) == 4, "a link is 4 bytes");
_Static_assert(sizeof(money_invoices_space) == 16, "a space record is 16 bytes");

extern const ev_module money_invoices_module;

const money_invoices_record *money_invoices_record_of(const money_invoices_slice *slice, uint32_t invoice);
bool money_invoices_exists(const money_invoices_slice *slice, uint32_t invoice);
uint32_t money_invoices_count(const money_invoices_slice *slice);
uint32_t money_invoices_by_checksum(const money_invoices_slice *slice, const uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
uint8_t money_invoices_state_of(const money_invoices_slice *slice, uint32_t invoice);
int64_t money_invoices_gross_cents(const money_invoices_slice *slice, uint32_t invoice);
core_str_t money_invoices_iban_of(const money_invoices_slice *slice, uint32_t invoice);
core_str_t money_invoices_code(const money_invoices_slice *slice, uint32_t invoice, uint8_t field);
core_str_t money_invoices_text_of(const money_invoices_slice *slice, uint32_t invoice, uint8_t field);
uint32_t money_invoices_text_capacity(const money_invoices_slice *slice, uint32_t invoice, uint8_t field);
int32_t money_invoices_found_day(const money_invoices_slice *slice, uint32_t invoice);
int32_t money_invoices_date(const money_invoices_slice *slice, uint32_t invoice);
int32_t money_invoices_due_day(const money_invoices_slice *slice, uint32_t invoice);
uint32_t money_invoices_twin(const money_invoices_slice *slice, uint32_t invoice);
uint16_t money_invoices_check_fields(const money_invoices_slice *slice, uint32_t invoice);
uint32_t money_invoices_problems(const money_invoices_slice *slice, uint32_t invoice);
bool money_invoices_notify_dates_hold(const money_invoices_slice *slice, uint32_t invoice, int32_t today);
bool money_invoices_link_live(const money_invoices_slice *slice, uint32_t invoice, const money_invoices_link *link);
uint8_t money_invoices_pay_state(const money_invoices_slice *slice, uint32_t invoice, const money_invoices_link *link);
bool money_invoices_should_notify(const money_invoices_slice *slice, uint32_t invoice, int32_t today,
                                  const money_invoices_link *link);
size_t money_invoices_waiting(const money_invoices_slice *slice, bool include_unreadable, money_invoices_page *page);
size_t money_invoices_of_request(const money_invoices_slice *slice, uint32_t request, uint32_t *ids, size_t capacity);
size_t money_invoices_of_ledger_entry(const money_invoices_slice *slice, uint32_t entry, uint32_t *ids, size_t capacity);
bool money_invoices_space_of(const money_invoices_slice *slice, money_invoices_space *space);
core_str_t money_invoices_kind_name(uint8_t kind);

#endif
