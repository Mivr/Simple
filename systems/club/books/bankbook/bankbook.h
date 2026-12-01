#ifndef BANKBOOK_H
#define BANKBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/base/kit/kit.h"

enum {
    BANKBOOK_ACCOUNTS_CAP = 16,
    BANKBOOK_STATEMENTS_CAP = 1024,
    BANKBOOK_LINES_CAP = 16384,
    BANKBOOK_POOL_BYTES = 2097152,
    BANKBOOK_TEXTS = 3,
    BANKBOOK_IBAN_MIN = 15,
    BANKBOOK_IBAN_MAX = 34,
    BANKBOOK_LABEL_MAX = 20,
    BANKBOOK_NAME_MAX = 140,
    BANKBOOK_REFERENCE_MAX = 140,
    BANKBOOK_PARTY_ACCOUNT_MAX = 34,
    BANKBOOK_REF_BYTES = 16,
    BANKBOOK_CHECKSUM_BYTES = 16,
    BANKBOOK_KINDS = 15,
    BANKBOOK_CURRENCY_MAX = 999,
    BANKBOOK_DAY_MIN = 10957,
    BANKBOOK_DAY_MAX = 47481,
    BANKBOOK_RANGE_DAYS_MAX = 400,
    BANKBOOK_VALUE_DAYS_MAX = 7,
    BANKBOOK_AMOUNT_MAX_CENTS = 100000000,
    BANKBOOK_REF_TEXT_MAX = 36,
    BANKBOOK_MAX_EMIT = 1,
    BANKBOOK_TYPE_VERSION = 1,
    BANKBOOK_SLICE = CLUB_SLICE_BOOKS + 0
};

static const int64_t BANKBOOK_BALANCE_MAX_CENTS = 10000000000;
static const int64_t BANKBOOK_NO_BALANCE = INT64_MIN;

enum {
    BANKBOOK_PUT_ACCOUNT = CLUB_BASE_BOOKS + CLUB_COMMANDS_AT,
    BANKBOOK_PUT_STATEMENT,
    BANKBOOK_PUT_LINE,
    BANKBOOK_PUT_TEXT,
    BANKBOOK_VOID,
    BANKBOOK_ACCOUNT_SET = CLUB_BASE_BOOKS + CLUB_FACTS_AT,
    BANKBOOK_STATEMENT_SET,
    BANKBOOK_LINE_SET,
    BANKBOOK_TEXT_SET,
    BANKBOOK_REJECTED,
    BANKBOOK_VOIDED
};

typedef enum {
    BANKBOOK_ACCOUNT_BANK = 1,
    BANKBOOK_ACCOUNT_PAYMENT_INSTITUTION = 2,
    BANKBOOK_ACCOUNT_ACQUIRER_WALLET = 3,
    BANKBOOK_ACCOUNT_OTHER = 4
} bankbook_account_kind_t;

typedef enum { BANKBOOK_SOURCE_FILE = 1, BANKBOOK_SOURCE_TYPED = 2, BANKBOOK_SOURCE_API = 3 } bankbook_source_t;

typedef enum {
    BANKBOOK_KIND_UNKNOWN = 0,
    BANKBOOK_KIND_CARD_SETTLEMENT = 1,
    BANKBOOK_KIND_FEE = 2,
    BANKBOOK_KIND_TRANSFER_IN = 3,
    BANKBOOK_KIND_TRANSFER_OUT = 4,
    BANKBOOK_KIND_OWN_TRANSFER = 5,
    BANKBOOK_KIND_PAYOUT = 6,
    BANKBOOK_KIND_CASH_DEPOSIT = 7,
    BANKBOOK_KIND_CASH_WITHDRAWAL = 8,
    BANKBOOK_KIND_CARD_PAYMENT = 9,
    BANKBOOK_KIND_TAX = 10,
    BANKBOOK_KIND_SALARY = 11,
    BANKBOOK_KIND_INTEREST = 12,
    BANKBOOK_KIND_REFUND = 13,
    BANKBOOK_KIND_OTHER = 14
} bankbook_kind_t;

enum { BANKBOOK_LINE_AGGREGATE = 1, BANKBOOK_LINE_NAME_CUT = 2, BANKBOOK_LINE_REFERENCE_CUT = 4 };

typedef enum { BANKBOOK_TEXT_NAME = 1, BANKBOOK_TEXT_REFERENCE = 2, BANKBOOK_TEXT_PARTY_ACCOUNT = 3 } bankbook_text_t;

typedef enum { BANKBOOK_VOID_LINE = 1, BANKBOOK_VOID_STATEMENT = 2 } bankbook_void_what_t;

typedef enum {
    BANKBOOK_VOID_DUPLICATE = 1,
    BANKBOOK_VOID_WRONG_IMPORT = 2,
    BANKBOOK_VOID_OTHER = 3
} bankbook_void_reason_t;

typedef enum {
    BANKBOOK_REJECT_BAD_FIELD = 1,
    BANKBOOK_REJECT_BAD_DATE = 2,
    BANKBOOK_REJECT_BAD_AMOUNT = 3,
    BANKBOOK_REJECT_UNKNOWN = 4,
    BANKBOOK_REJECT_NOT_ACTIVE = 5,
    BANKBOOK_REJECT_CLOSED = 6,
    BANKBOOK_REJECT_CHANGED = 7,
    BANKBOOK_REJECT_FIXED = 8,
    BANKBOOK_REJECT_HAS_LINES = 9,
    BANKBOOK_REJECT_FULL = 10,
    BANKBOOK_REJECT_TEXTS_FULL = 11,
    BANKBOOK_REJECT_TEXT_ORDER = 12,
    BANKBOOK_REJECT_TEXT_DONE = 13,
    BANKBOOK_REJECT_VOIDED = 14
} bankbook_reject_t;

typedef struct {
    uint8_t account;
    uint8_t kind;
    uint16_t currency;
    int32_t opened_day;
    int32_t closed_day;
    uint8_t iban_len;
    uint8_t label_len;
    uint16_t reserved;
    char iban[BANKBOOK_IBAN_MAX];
    char label[BANKBOOK_LABEL_MAX];
    uint8_t reserved2[2];
} bankbook_account_t;

typedef struct {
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
    uint8_t checksum[BANKBOOK_CHECKSUM_BYTES];
    uint8_t void_reason;
    uint8_t reserved[7];
} bankbook_statement_t;

typedef struct {
    uint32_t line;
    uint16_t statement;
    uint8_t account;
    uint8_t kind;
    int32_t booked_day;
    int32_t value_day;
    int64_t amount_cents;
    int64_t balance_cents;
    uint8_t bank_ref[BANKBOOK_REF_BYTES];
    uint16_t rows;
    uint8_t flags;
    uint8_t name_len;
    uint8_t reference_len;
    uint8_t party_account_len;
    uint16_t seq;
    uint16_t subtype;
    uint8_t void_reason;
    uint8_t reserved[13];
} bankbook_line_t;

typedef struct {
    uint32_t id;
    uint8_t what;
    uint8_t reason;
    uint16_t reserved;
    uint32_t person;
    uint32_t reserved2;
    int64_t decided_utc;
} bankbook_void_t;

typedef struct {
    uint32_t id;
    int32_t day;
    uint16_t command;
    uint8_t reason;
    uint8_t field;
    uint32_t reserved;
} bankbook_rejected_t;

typedef struct {
    uint32_t at;
    uint8_t declared;
    uint8_t received;
    uint8_t next_part;
    uint8_t n_parts;
} bankbook_text_ref_t;

typedef struct {
    bankbook_line_t line;
    bankbook_text_ref_t refs[BANKBOOK_TEXTS];
} bankbook_line_rec_t;

typedef struct {
    bankbook_account_t accounts[BANKBOOK_ACCOUNTS_CAP];
    bankbook_statement_t statements[BANKBOOK_STATEMENTS_CAP];
    bankbook_line_rec_t lines[BANKBOOK_LINES_CAP];
    uint8_t pool[BANKBOOK_POOL_BYTES];
    uint32_t n_accounts;
    uint32_t n_statements;
    uint32_t n_lines;
    uint32_t pool_used;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t reserved[2];
} bankbook_slice_t;

typedef struct {
    int32_t needed_from;
    int32_t needed_to;
    uint32_t covered_days;
    int32_t first_gap_day;
    int32_t balance_break_day;
    uint16_t incomplete_statement;
    uint16_t no_file_statement;
    int64_t closing_cents;
    uint8_t ok;
    uint8_t closed_not_zero;
    uint8_t reserved[14];
} bankbook_coverage_t;

typedef struct {
    uint32_t accounts_used;
    uint32_t accounts_free;
    uint32_t statements_used;
    uint32_t statements_free;
    uint32_t lines_used;
    uint32_t lines_free;
    uint32_t pool_used;
    uint32_t pool_free;
} bankbook_space_t;

_Static_assert(sizeof(bankbook_account_t) == 72, "the account payloads are 72 bytes");
_Static_assert(offsetof(bankbook_account_t, currency) == 2, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, opened_day) == 4, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, closed_day) == 8, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, iban_len) == 12, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, label_len) == 13, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, reserved) == 14, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, iban) == 16, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, label) == 50, "bankbook_account_t has no implicit padding");
_Static_assert(offsetof(bankbook_account_t, reserved2) == 70, "bankbook_account_t has no implicit padding");
_Static_assert(sizeof(bankbook_statement_t) == 64, "the statement payloads are 64 bytes");
_Static_assert(offsetof(bankbook_statement_t, account) == 2, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, source) == 3, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, from_day) == 4, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, to_day) == 8, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, file) == 12, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, opening_cents) == 16, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, closing_cents) == 24, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, n_lines) == 32, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, source_file) == 36, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, checksum) == 40, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, void_reason) == 56, "bankbook_statement_t has no implicit padding");
_Static_assert(offsetof(bankbook_statement_t, reserved) == 57, "bankbook_statement_t has no implicit padding");
_Static_assert(sizeof(bankbook_line_t) == 72, "the line payloads are 72 bytes");
_Static_assert(offsetof(bankbook_line_t, statement) == 4, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, account) == 6, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, kind) == 7, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, booked_day) == 8, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, value_day) == 12, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, amount_cents) == 16, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, balance_cents) == 24, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, bank_ref) == 32, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, rows) == 48, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, flags) == 50, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, name_len) == 51, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, reference_len) == 52, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, party_account_len) == 53, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, seq) == 54, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, subtype) == 56, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, void_reason) == 58, "bankbook_line_t has no implicit padding");
_Static_assert(offsetof(bankbook_line_t, reserved) == 59, "bankbook_line_t has no implicit padding");
_Static_assert(sizeof(bankbook_void_t) == 24, "the void payloads are 24 bytes");
_Static_assert(offsetof(bankbook_void_t, what) == 4, "bankbook_void_t has no implicit padding");
_Static_assert(offsetof(bankbook_void_t, reason) == 5, "bankbook_void_t has no implicit padding");
_Static_assert(offsetof(bankbook_void_t, reserved) == 6, "bankbook_void_t has no implicit padding");
_Static_assert(offsetof(bankbook_void_t, person) == 8, "bankbook_void_t has no implicit padding");
_Static_assert(offsetof(bankbook_void_t, reserved2) == 12, "bankbook_void_t has no implicit padding");
_Static_assert(offsetof(bankbook_void_t, decided_utc) == 16, "bankbook_void_t has no implicit padding");
_Static_assert(sizeof(bankbook_rejected_t) == 16, "BANKBOOK_REJECTED payload is 16 bytes");
_Static_assert(offsetof(bankbook_rejected_t, day) == 4, "bankbook_rejected_t has no implicit padding");
_Static_assert(offsetof(bankbook_rejected_t, command) == 8, "bankbook_rejected_t has no implicit padding");
_Static_assert(offsetof(bankbook_rejected_t, reason) == 10, "bankbook_rejected_t has no implicit padding");
_Static_assert(offsetof(bankbook_rejected_t, field) == 11, "bankbook_rejected_t has no implicit padding");
_Static_assert(offsetof(bankbook_rejected_t, reserved) == 12, "bankbook_rejected_t has no implicit padding");
_Static_assert(sizeof(bankbook_text_ref_t) == 8, "a text reference is 8 bytes");
_Static_assert(sizeof(bankbook_line_rec_t) == 96, "a stored line is 96 bytes");
_Static_assert(offsetof(bankbook_line_rec_t, refs) == 72, "bankbook_line_rec_t has no implicit padding");
_Static_assert(offsetof(bankbook_slice_t, statements) == 1152, "bankbook_slice_t has no implicit padding");
_Static_assert(offsetof(bankbook_slice_t, lines) == 66688, "bankbook_slice_t has no implicit padding");
_Static_assert(offsetof(bankbook_slice_t, pool) == 1639552, "bankbook_slice_t has no implicit padding");
_Static_assert(offsetof(bankbook_slice_t, n_accounts) == 3736704, "bankbook_slice_t has no implicit padding");
_Static_assert(sizeof(bankbook_slice_t) == 3736736, "the bankbook slice is 3,736,736 bytes");
_Static_assert(sizeof(bankbook_coverage_t) == 48, "bankbook_coverage_t is 48 bytes");
_Static_assert(offsetof(bankbook_coverage_t, covered_days) == 8, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, first_gap_day) == 12, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, balance_break_day) == 16, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, incomplete_statement) == 20, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, no_file_statement) == 22, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, closing_cents) == 24, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, ok) == 32, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, closed_not_zero) == 33, "bankbook_coverage_t has no implicit padding");
_Static_assert(offsetof(bankbook_coverage_t, reserved) == 34, "bankbook_coverage_t has no implicit padding");
_Static_assert(sizeof(bankbook_space_t) == 32, "bankbook_space_t has no implicit padding");
_Static_assert(sizeof(textparts_part_t) <= EV_PAYLOAD_BYTES, "a text part fits an event");
_Static_assert(BANKBOOK_NAME_MAX <= TEXTPARTS_PART_BYTES * TEXTPARTS_MAX_PARTS, "the longest text fits textparts");
_Static_assert(BANKBOOK_PARTY_ACCOUNT_MAX <= TEXTPARTS_PART_BYTES, "a party account travels as one part");
_Static_assert(BANKBOOK_PUT_ACCOUNT == 0x1000, "bankbook commands are 0x1000..0x1004");
_Static_assert(BANKBOOK_VOID == 0x1004, "bankbook commands are 0x1000..0x1004");
_Static_assert(BANKBOOK_ACCOUNT_SET == 0x1040, "bankbook facts are 0x1040..0x1045");
_Static_assert(BANKBOOK_VOIDED == 0x1045, "bankbook facts are 0x1040..0x1045");
_Static_assert(BANKBOOK_SLICE == 56, "BANKBOOK_SLICE is CLUB_SLICE_BOOKS + 0");

extern const ev_type_t bankbook_types[];
extern const size_t bankbook_n_types;
extern const club_module_t bankbook_module;

void bankbook_fold(void *slice, const ev_t *event);
void bankbook_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

const bankbook_account_t *bankbook_account(const bankbook_slice_t *slice, uint8_t account);
size_t bankbook_accounts(const bankbook_slice_t *slice, const bankbook_account_t **out, size_t cap);
uint8_t bankbook_account_by_label(const bankbook_slice_t *slice, core_str_t label);
bool bankbook_active(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day);
const bankbook_statement_t *bankbook_statement(const bankbook_slice_t *slice, uint16_t statement);
size_t bankbook_statements_of(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day,
                              uint16_t *out, size_t cap);
bool bankbook_statement_done(const bankbook_slice_t *slice, uint16_t statement, uint32_t *lines, int64_t *sum);
bool bankbook_coverage(const bankbook_slice_t *slice, uint8_t account, int32_t month_day, bankbook_coverage_t *out);
const bankbook_line_t *bankbook_line(const bankbook_slice_t *slice, uint32_t line);
bool bankbook_line_euro(const bankbook_slice_t *slice, uint32_t line, int64_t *euro);
uint32_t bankbook_line_by_ref(const bankbook_slice_t *slice, uint8_t account, const uint8_t bank_ref[BANKBOOK_REF_BYTES],
                              bool aggregate);
size_t bankbook_lines_between(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day,
                              size_t skip, uint32_t *out, size_t cap, size_t *matched);
core_str_t bankbook_text(const bankbook_slice_t *slice, uint32_t line, uint8_t field);
core_str_t bankbook_kind_name(uint8_t kind);
bool bankbook_kind_from_name(core_str_t name, uint8_t *kind);
bool bankbook_ref_from_text(core_str_t text, uint8_t out[BANKBOOK_REF_BYTES]);
size_t bankbook_ref_to_text(const uint8_t ref[BANKBOOK_REF_BYTES], char *out, size_t cap);
bool bankbook_space(const bankbook_slice_t *slice, bankbook_space_t *out);
#endif
