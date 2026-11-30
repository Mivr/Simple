#ifndef INVOICES_H
#define INVOICES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/money/ledger/ledger.h"

enum {
    INVOICES_CAP = 8192,
    INVOICES_IBANS_CAP = 1024,
    INVOICES_TEXT_POOL = 1572864,
    INVOICES_TEXT_REFS = 7,
    INVOICES_CHECKSUM_BYTES = 16,
    INVOICES_FIELDS = 16,
    INVOICES_PATH_MAX = 255,
    INVOICES_DRIVE_ID_MAX = 64,
    INVOICES_SUPPLIER_MAX = 120,
    INVOICES_NUMBER_MAX = 32,
    INVOICES_VAT_NO_MIN = 4,
    INVOICES_VAT_NO_MAX = 14,
    INVOICES_NOTE_MAX = 160,
    INVOICES_EIK_MAX = 13,
    INVOICES_BIC_MAX = 11,
    INVOICES_IBAN_MIN = 15,
    INVOICES_IBAN_MAX = 34,
    INVOICES_AMOUNT_MAX_CENTS = 100000000,
    INVOICES_DAY_MIN = 10957,
    INVOICES_DAY_MAX = 47481,
    INVOICES_CURRENCY_MAX = 999,
    INVOICES_CURRENCY_EUR = 978,
    INVOICES_CURRENCY_BGN = 975,
    INVOICES_BGN_PER_EUR_SCALED = 195583,
    INVOICES_BGN_RATE_SCALE = 100000,
    INVOICES_CONFIDENCE_MAX = 100,
    INVOICES_UNPAID_AFTER_DAYS = 14,
    INVOICES_NOTIFY_WINDOW_DAYS = 60,
    INVOICES_RAISE_PER_TICK = 1,
    INVOICES_TOTALS_TOLERANCE_CENTS = 2,
    INVOICES_CASH_DAYS_BEFORE = 2,
    INVOICES_CASH_DAYS_AFTER = 7,
    INVOICES_MAX_EMIT = 1,
    INVOICES_TYPE_VERSION = 1,
    INVOICES_SUBSYSTEM = CLUB_BASE_INVOICES >> 8,
    INVOICES_SLICE = CLUB_SLICE_INVOICES,
    INVOICES_TEXTS_SLICE = CLUB_SLICE_INVOICES + 1
};

enum {
    INVOICES_ADD_FILE = CLUB_BASE_INVOICES + CLUB_COMMANDS_AT,
    INVOICES_PUT_READING,
    INVOICES_CORRECT,
    INVOICES_PUT_TEXT,
    INVOICES_MARK,
    INVOICES_SET_PAYMENT,
    INVOICES_FILE_ADDED = CLUB_BASE_INVOICES + CLUB_FACTS_AT,
    INVOICES_READING_SET,
    INVOICES_CORRECTED,
    INVOICES_TEXT_SET,
    INVOICES_MARKED,
    INVOICES_PAYMENT_SET,
    INVOICES_REJECTED
};

typedef enum {
    INVOICES_FIELD_SUPPLIER = 1,
    INVOICES_FIELD_EIK = 2,
    INVOICES_FIELD_VAT_NO = 3,
    INVOICES_FIELD_IBAN = 4,
    INVOICES_FIELD_BIC = 5,
    INVOICES_FIELD_NUMBER = 6,
    INVOICES_FIELD_ISSUED = 7,
    INVOICES_FIELD_TAX_EVENT = 8,
    INVOICES_FIELD_DUE = 9,
    INVOICES_FIELD_NET = 10,
    INVOICES_FIELD_VAT = 11,
    INVOICES_FIELD_GROSS = 12,
    INVOICES_FIELD_CURRENCY = 13,
    INVOICES_FIELD_METHOD = 14,
    INVOICES_FIELD_KIND = 15,
    INVOICES_FIELD_PRINTED_PAID = 16,
    INVOICES_FIELD_PATH = 17,
    INVOICES_FIELD_DRIVE_ID = 18,
    INVOICES_FIELD_READER_NOTE = 19,
    INVOICES_FIELD_PERSON_NOTE = 20
} invoices_field_t;

enum {
    INVOICES_MASK_TEXTS = 0x0025,
    INVOICES_MASK_CODES = 0x001A,
    INVOICES_MASK_NUMBERS = 0xFFC0,
    INVOICES_MASK_KEY = 0x1863,
    INVOICES_MASK_PAYMENT = 0x580A,
    INVOICES_MASK_ALL = 0xFFFF
};

typedef enum {
    INVOICES_NEW = 1,
    INVOICES_READ = 2,
    INVOICES_UNREADABLE = 3,
    INVOICES_NOT_INVOICE = 4,
    INVOICES_SKIPPED = 5
} invoices_state_t;

typedef enum { INVOICES_VERDICT_NONE = 0, INVOICES_VERDICT_INVOICE = 1, INVOICES_VERDICT_NOT_INVOICE = 2 } invoices_verdict_t;

typedef enum {
    INVOICES_KIND_INVOICE = 1,
    INVOICES_KIND_CREDIT_NOTE = 2,
    INVOICES_KIND_DEBIT_NOTE = 3,
    INVOICES_KIND_PROFORMA = 4
} invoices_kind_t;

typedef enum {
    INVOICES_METHOD_NONE = 0,
    INVOICES_METHOD_BANK = 1,
    INVOICES_METHOD_CARD = 2,
    INVOICES_METHOD_CASH = 3,
    INVOICES_METHOD_OTHER = 4
} invoices_method_t;

typedef enum {
    INVOICES_MIME_PDF = 1,
    INVOICES_MIME_IMAGE = 2,
    INVOICES_MIME_SHEET = 3,
    INVOICES_MIME_DOCUMENT = 4,
    INVOICES_MIME_OTHER = 5
} invoices_mime_t;

enum { INVOICES_FLAG_PRINTED_PAID = 1, INVOICES_FLAG_CLAUDE = 2 };

typedef enum {
    INVOICES_PAID_BY_NONE = 0,
    INVOICES_PAID_BY_REQUEST = 1,
    INVOICES_PAID_BY_LEDGER = 2,
    INVOICES_PAID_ELSEWHERE = 3
} invoices_paid_by_t;

typedef enum {
    INVOICES_REQUEST_UNKNOWN = 0,
    INVOICES_REQUEST_REQUESTED = 1,
    INVOICES_REQUEST_PAID = 2,
    INVOICES_REQUEST_CANCELLED = 3
} invoices_request_status_t;

typedef enum {
    INVOICES_PAY_NOT_PAYABLE = 0,
    INVOICES_PAY_UNPAID = 1,
    INVOICES_PAY_REQUESTED = 2,
    INVOICES_PAY_PAID = 3
} invoices_pay_t;

enum {
    INVOICES_PROBLEM_UNREADABLE = 1,
    INVOICES_PROBLEM_REVIEW = 2,
    INVOICES_PROBLEM_MISSING = 4,
    INVOICES_PROBLEM_EIK_CHECK = 8,
    INVOICES_PROBLEM_IBAN_CHECK = 16,
    INVOICES_PROBLEM_TOTALS = 32,
    INVOICES_PROBLEM_INCOMPLETE = 64,
    INVOICES_PROBLEM_TWIN = 128
};

typedef enum {
    INVOICES_LIST_UNPAID = 1,
    INVOICES_LIST_PAID = 2,
    INVOICES_LIST_ALL = 3,
    INVOICES_LIST_PROBLEMS = 4
} invoices_list_status_t;

typedef enum {
    INVOICES_REJECT_BAD_FIELD = 1,
    INVOICES_REJECT_BAD_DATE = 2,
    INVOICES_REJECT_BAD_AMOUNT = 3,
    INVOICES_REJECT_UNKNOWN = 4,
    INVOICES_REJECT_PERSON_DECIDED = 5,
    INVOICES_REJECT_ALREADY_READ = 6,
    INVOICES_REJECT_ALREADY_MARKED = 7,
    INVOICES_REJECT_NOT_PAYABLE = 8,
    INVOICES_REJECT_UNUSABLE = 9,
    INVOICES_REJECT_ALREADY_LINKED = 10,
    INVOICES_REJECT_NOT_LINKED = 11,
    INVOICES_REJECT_REQUEST_ACTIVE = 12,
    INVOICES_REJECT_LINKED = 13,
    INVOICES_REJECT_FULL = 14,
    INVOICES_REJECT_IBANS_FULL = 15,
    INVOICES_REJECT_TEXTS_FULL = 16,
    INVOICES_REJECT_TEXT_ORDER = 17,
    INVOICES_REJECT_TEXT_DONE = 18
} invoices_reject_t;

typedef struct {
    uint32_t invoice;
    uint32_t size;
    int64_t seen_utc;
    int64_t modified_utc;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    uint8_t mime;
    uint8_t path_len;
    uint8_t drive_id_len;
    uint8_t reserved[29];
} invoices_file_t;

typedef struct {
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
    uint8_t confidence[INVOICES_FIELDS];
    int64_t decided_utc;
} invoices_reading_t;

typedef struct {
    uint32_t invoice;
    uint32_t person;
    int64_t decided_utc;
    uint8_t verdict;
    uint8_t note_len;
    uint8_t reserved[6];
} invoices_mark_t;

typedef struct {
    uint32_t invoice;
    uint32_t reference;
    uint32_t person;
    uint8_t paid_by;
    uint8_t note_len;
    uint8_t reserved[2];
    int64_t decided_utc;
} invoices_payment_t;

typedef struct {
    uint32_t invoice;
    uint32_t reference;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t reserved;
} invoices_rejected_t;

_Static_assert(sizeof(invoices_file_t) == 72, "the file payloads are 72 bytes");
_Static_assert(offsetof(invoices_file_t, size) == 4, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, seen_utc) == 8, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, modified_utc) == 16, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, checksum) == 24, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, mime) == 40, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, path_len) == 41, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, drive_id_len) == 42, "invoices_file_t has no implicit padding");
_Static_assert(offsetof(invoices_file_t, reserved) == 43, "invoices_file_t has no implicit padding");
_Static_assert(sizeof(invoices_reading_t) == 72, "the reading payloads are 72 bytes");
_Static_assert(offsetof(invoices_reading_t, issued_day) == 4, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, tax_day) == 8, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, due_day) == 12, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, net_cents) == 16, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, vat_cents) == 20, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, gross_cents) == 24, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, currency) == 28, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, outcome) == 30, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, kind) == 31, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, method) == 32, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, flags) == 33, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, fields) == 34, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, codes) == 36, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, supplier_len) == 38, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, number_len) == 39, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, vat_no_len) == 40, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, note_len) == 41, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, review) == 42, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, person) == 44, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, confidence) == 48, "invoices_reading_t has no implicit padding");
_Static_assert(offsetof(invoices_reading_t, decided_utc) == 64, "invoices_reading_t has no implicit padding");
_Static_assert(sizeof(invoices_mark_t) == 24, "the mark payloads are 24 bytes");
_Static_assert(offsetof(invoices_mark_t, person) == 4, "invoices_mark_t has no implicit padding");
_Static_assert(offsetof(invoices_mark_t, decided_utc) == 8, "invoices_mark_t has no implicit padding");
_Static_assert(offsetof(invoices_mark_t, verdict) == 16, "invoices_mark_t has no implicit padding");
_Static_assert(offsetof(invoices_mark_t, note_len) == 17, "invoices_mark_t has no implicit padding");
_Static_assert(offsetof(invoices_mark_t, reserved) == 18, "invoices_mark_t has no implicit padding");
_Static_assert(sizeof(invoices_payment_t) == 24, "the payment payloads are 24 bytes");
_Static_assert(offsetof(invoices_payment_t, reference) == 4, "invoices_payment_t has no implicit padding");
_Static_assert(offsetof(invoices_payment_t, person) == 8, "invoices_payment_t has no implicit padding");
_Static_assert(offsetof(invoices_payment_t, paid_by) == 12, "invoices_payment_t has no implicit padding");
_Static_assert(offsetof(invoices_payment_t, note_len) == 13, "invoices_payment_t has no implicit padding");
_Static_assert(offsetof(invoices_payment_t, reserved) == 14, "invoices_payment_t has no implicit padding");
_Static_assert(offsetof(invoices_payment_t, decided_utc) == 16, "invoices_payment_t has no implicit padding");
_Static_assert(sizeof(invoices_rejected_t) == 16, "INVOICES_REJECTED payload is 16 bytes");
_Static_assert(offsetof(invoices_rejected_t, reference) == 4, "invoices_rejected_t has no implicit padding");
_Static_assert(offsetof(invoices_rejected_t, command) == 8, "invoices_rejected_t has no implicit padding");
_Static_assert(offsetof(invoices_rejected_t, reason) == 10, "invoices_rejected_t has no implicit padding");
_Static_assert(offsetof(invoices_rejected_t, field) == 11, "invoices_rejected_t has no implicit padding");
_Static_assert(offsetof(invoices_rejected_t, reserved) == 12, "invoices_rejected_t has no implicit padding");
_Static_assert(sizeof(textparts_part_t) <= EV_PAYLOAD_BYTES, "a text part fits an event");

typedef struct {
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
    uint16_t pending;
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
} invoices_record_t;

typedef struct {
    char iban[INVOICES_IBAN_MAX];
    uint8_t len;
    uint8_t reserved;
} invoices_iban_t;

typedef struct {
    invoices_record_t records[INVOICES_CAP];
    invoices_iban_t ibans[INVOICES_IBANS_CAP];
    uint32_t n_records;
    uint32_t n_ibans;
    uint32_t n_rejected;
    uint32_t reserved;
} invoices_slice_t;

typedef struct {
    uint32_t at;
    uint8_t declared;
    uint8_t received;
    uint8_t next_part;
    uint8_t n_parts;
} invoices_text_ref_t;

typedef struct {
    uint32_t used;
    uint32_t n_refused;
    uint32_t reserved[2];
    invoices_text_ref_t refs[INVOICES_CAP][INVOICES_TEXT_REFS];
    uint8_t pool[INVOICES_TEXT_POOL];
} invoices_texts_t;

_Static_assert(sizeof(invoices_record_t) == 136, "a record is 136 bytes");
_Static_assert(offsetof(invoices_record_t, modified_utc) == 8, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, decided_utc) == 16, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, checksum) == 24, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, size) == 40, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, issued_day) == 44, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, gross_cents) == 64, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, paid_ref) == 68, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, decided_by) == 72, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, corrected) == 76, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, currency) == 78, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, iban) == 80, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, pending) == 82, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, mime) == 84, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, paid_by) == 90, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, eik) == 91, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, bic) == 104, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, reserved) == 115, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, confidence) == 116, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, review) == 132, "invoices_record_t has no implicit padding");
_Static_assert(offsetof(invoices_record_t, reserved2) == 134, "invoices_record_t has no implicit padding");
_Static_assert(sizeof(invoices_iban_t) == 36, "an IBAN entry is 36 bytes");
_Static_assert(offsetof(invoices_slice_t, ibans) == 1114112, "invoices_slice_t has no implicit padding");
_Static_assert(offsetof(invoices_slice_t, n_records) == 1150976, "invoices_slice_t has no implicit padding");
_Static_assert(sizeof(invoices_slice_t) == 1150992, "the invoices slice is 1,150,992 bytes");
_Static_assert(sizeof(invoices_text_ref_t) == 8, "a text reference is 8 bytes");
_Static_assert(offsetof(invoices_texts_t, refs) == 16, "invoices_texts_t has no implicit padding");
_Static_assert(offsetof(invoices_texts_t, pool) == 458768, "invoices_texts_t has no implicit padding");
_Static_assert(sizeof(invoices_texts_t) == 2031632, "the invoices text slice is 2,031,632 bytes");
_Static_assert(INVOICES_IBANS_CAP < UINT16_MAX, "an IBAN reference fits 16 bits");
_Static_assert(INVOICES_PATH_MAX <= UINT8_MAX, "every text length fits 8 bits");
_Static_assert(INVOICES_NOTE_MAX <= UINT8_MAX, "every text length fits 8 bits");
_Static_assert(INVOICES_NOTE_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "the longest text fits textparts");
_Static_assert(INVOICES_IBAN_MAX <= TEXTPARTS_PART_BYTES, "a code travels as one part");
_Static_assert(INVOICES_FIELDS == 16, "a field mask fits 16 bits");

typedef struct {
    const void *ctx;
    uint8_t (*status)(const void *ctx, uint32_t request);
} invoices_requests_t;

typedef struct {
    int32_t from_day;
    int32_t to_day;
    uint8_t status;
    uint8_t reserved[7];
    core_str_t supplier;
} invoices_filter_t;

typedef struct {
    uint32_t records_free;
    uint32_t ibans_free;
    uint32_t text_free;
    uint32_t reserved;
} invoices_space_t;

_Static_assert(offsetof(invoices_filter_t, supplier) == 16, "invoices_filter_t has no implicit padding");
_Static_assert(sizeof(invoices_space_t) == 16, "invoices_space_t has no implicit padding");

extern const ev_type_t invoices_types[];
extern const size_t invoices_n_types;
extern const club_module_t invoices_module;

void invoices_fold(void *slice, const ev_t *event);
void invoices_texts_fold(void *slice, const ev_t *event);
void invoices_react(const void *const *slices, const ev_t *event, rx_emit_t *out);
void invoices_tick(const void *const *slices, const ev_t *event, rx_emit_t *out);

core_str_t invoices_field_name(uint8_t field);
bool invoices_field_from_name(core_str_t name, uint8_t *field);
core_str_t invoices_state_name(uint8_t state);
core_str_t invoices_kind_name(uint8_t kind);
bool invoices_kind_from_name(core_str_t name, uint8_t *kind);
core_str_t invoices_method_name(uint8_t method);
bool invoices_method_from_name(core_str_t name, uint8_t *method);
core_str_t invoices_mime_name(uint8_t mime);
uint8_t invoices_mime_from_type(core_str_t mime_type);
core_str_t invoices_currency_code(uint16_t currency);
bool invoices_currency_from_code(core_str_t code, uint16_t *currency);
bool invoices_iban_valid(core_str_t iban);
bool invoices_eik_valid(core_str_t eik);
bool invoices_to_euro(int64_t cents, uint16_t currency, int64_t *euro_cents);

const invoices_record_t *invoices_record(const invoices_slice_t *slice, uint32_t invoice);
bool invoices_exists(const invoices_slice_t *slice, uint32_t invoice);
uint32_t invoices_by_checksum(const invoices_slice_t *slice, const uint8_t checksum[INVOICES_CHECKSUM_BYTES]);
uint8_t invoices_state(const invoices_slice_t *slice, uint32_t invoice);
int64_t invoices_gross_cents(const invoices_slice_t *slice, uint32_t invoice);
core_str_t invoices_iban(const invoices_slice_t *slice, uint32_t invoice);
core_str_t invoices_code(const invoices_slice_t *slice, uint32_t invoice, uint8_t field);
int32_t invoices_date(const invoices_slice_t *slice, uint32_t invoice);
int32_t invoices_due_day(const invoices_slice_t *slice, uint32_t invoice);
int32_t invoices_found_day(const invoices_slice_t *slice, uint32_t invoice);
uint8_t invoices_pay_state(const invoices_slice_t *slice, const ledger_slice_t *ledger, const invoices_requests_t *requests,
                           uint32_t invoice);
uint32_t invoices_twin(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice);
uint16_t invoices_check_fields(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice);
uint32_t invoices_problems(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice);
bool invoices_should_notify(const invoices_slice_t *slice, const invoices_texts_t *texts, const ledger_slice_t *ledger,
                            const invoices_requests_t *requests, uint32_t invoice, int32_t today);

size_t invoices_waiting(const invoices_slice_t *slice, bool include_unreadable, size_t skip, uint32_t *out, size_t cap,
                        size_t *matched);
size_t invoices_list(const invoices_slice_t *slice, const invoices_texts_t *texts, const ledger_slice_t *ledger,
                     const invoices_requests_t *requests, const invoices_filter_t *filter, size_t skip, uint32_t *out,
                     size_t cap, size_t *matched);
size_t invoices_of_request(const invoices_slice_t *slice, uint32_t request, uint32_t *out, size_t cap);
size_t invoices_of_ledger_entry(const invoices_slice_t *slice, uint32_t entry, uint32_t *out, size_t cap);
size_t invoices_cash_candidates(const invoices_slice_t *slice, const ledger_slice_t *ledger, uint32_t invoice,
                                uint32_t *entries, size_t cap);

core_str_t invoices_text(const invoices_texts_t *texts, uint32_t invoice, uint8_t field);
bool invoices_text_waiting(const invoices_texts_t *texts, uint32_t invoice, uint8_t field);
bool invoices_space(const invoices_slice_t *slice, const invoices_texts_t *texts, invoices_space_t *out);
#endif
