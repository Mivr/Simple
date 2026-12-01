#ifndef RECON_H
#define RECON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/textparts/textparts.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/base/kit/kit.h"
#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/money/ledger/ledger.h"

enum {
    RECON_MATCHES_CAP = 16384,
    RECON_MEMBERS_CAP = 40960,
    RECON_MATCH_MEMBERS_MAX = 32,
    RECON_SUBJECT_MATCHES_MAX = 255,
    RECON_MONTHS_CAP = 240,
    RECON_POOL_BYTES = 524288,
    RECON_TEXTS = 2,
    RECON_NOTE_MAX = 160,
    RECON_REASONS = 12,
    RECON_MAX_EMIT = 1,
    RECON_TYPE_VERSION = 1,
    RECON_SLICE = CLUB_SLICE_BOOKS + 1
};

enum {
    RECON_ADD_MEMBER = CLUB_BASE_BOOKS + CLUB_COMMANDS_AT + 0x10,
    RECON_DISSOLVE,
    RECON_PUT_TEXT,
    RECON_MEMBER_ADDED = CLUB_BASE_BOOKS + CLUB_FACTS_AT + 0x10,
    RECON_DISSOLVED,
    RECON_TEXT_SET,
    RECON_REJECTED
};

typedef enum { RECON_LINE = 1, RECON_CASH = 2, RECON_INVOICE = 3, RECON_REQUEST = 4, RECON_REASON = 5 } recon_kind_t;

typedef enum {
    RECON_REASON_FEE = 1,
    RECON_REASON_CARD_INCOME = 2,
    RECON_REASON_SALARY = 3,
    RECON_REASON_CONTRIBUTIONS = 4,
    RECON_REASON_OWNER = 5,
    RECON_REASON_OWN_TRANSFER = 6,
    RECON_REASON_REFUND = 7,
    RECON_REASON_UNDOCUMENTED = 8,
    RECON_REASON_OTHER = 9,
    RECON_REASON_VAT = 10,
    RECON_REASON_OTHER_TAX = 11,
    RECON_REASON_COUNT_DIFFERENCE = 12
} recon_reason_t;

typedef enum {
    RECON_UNDOCUMENTED_ALL = 0,
    RECON_UNDOCUMENTED_SHIFT_PAY = 1,
    RECON_UNDOCUMENTED_PURCHASE = 2,
    RECON_UNDOCUMENTED_OTHER = 3
} recon_undocumented_t;

enum { RECON_MATCH_DISSOLVED = 1, RECON_MATCH_BALANCED = 2 };

typedef enum { RECON_TEXT_NOTE = 1, RECON_TEXT_DISSOLVE = 2 } recon_text_t;

typedef enum {
    RECON_REJECT_BAD_FIELD = 1,
    RECON_REJECT_UNKNOWN = 2,
    RECON_REJECT_DISSOLVED = 3,
    RECON_REJECT_MATCH_FULL = 4,
    RECON_REJECT_TWICE = 5,
    RECON_REJECT_NOT_USABLE = 6,
    RECON_REJECT_SIGN = 7,
    RECON_REJECT_OVER = 8,
    RECON_REJECT_CLOSED = 9,
    RECON_REJECT_FULL = 10,
    RECON_REJECT_TEXTS_FULL = 11,
    RECON_REJECT_TEXT_ORDER = 12,
    RECON_REJECT_TEXT_DONE = 13,
    RECON_REJECT_NO_MONEY = 14,
    RECON_REJECT_SPAN = 15
} recon_reject_t;

typedef struct {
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
} recon_member_t;

typedef struct {
    uint32_t match;
    uint32_t person;
    int64_t decided_utc;
    uint8_t reason_len;
    uint8_t reserved[7];
} recon_dissolve_t;

typedef struct {
    uint32_t match;
    uint32_t ref;
    uint16_t command;
    uint8_t reason;
    uint8_t kind;
    uint32_t reserved;
} recon_rejected_t;

typedef struct {
    int32_t month_day;
    uint16_t n_members;
    uint16_t flags;
    int64_t sum_cents;
    uint32_t first;
    uint32_t last;
    uint32_t opened_by;
    uint32_t dissolved_by;
} recon_match_t;

typedef struct {
    uint32_t match;
    uint32_t next;
    uint32_t ref;
    int32_t night;
    uint32_t payee;
    uint32_t decided_by;
    int64_t amount_cents;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    uint8_t flags;
    uint32_t reserved;
} recon_member_rec_t;

typedef struct {
    int32_t month_day;
    uint32_t unbalanced;
} recon_month_t;

typedef struct {
    recon_match_t matches[RECON_MATCHES_CAP];
    recon_member_rec_t members[RECON_MEMBERS_CAP];
    int64_t line_allocated[BANKBOOK_LINES_CAP];
    int64_t cash_allocated[LEDGER_ENTRIES_CAP];
    int64_t invoice_allocated[INVOICES_CAP];
    int64_t request_allocated[PAYREQ_CAP];
    uint8_t line_unbalanced[BANKBOOK_LINES_CAP];
    uint8_t cash_unbalanced[LEDGER_ENTRIES_CAP];
    uint8_t invoice_unbalanced[INVOICES_CAP];
    uint8_t request_unbalanced[PAYREQ_CAP];
    recon_month_t months[RECON_MONTHS_CAP];
    bankbook_text_ref_t refs[RECON_MATCHES_CAP][RECON_TEXTS];
    uint8_t pool[RECON_POOL_BYTES];
    uint32_t n_matches;
    uint32_t n_members;
    uint32_t pool_used;
    uint32_t n_rejected;
    uint32_t n_refused;
    uint32_t n_months;
    uint32_t reserved[2];
} recon_slice_t;

typedef struct {
    uint32_t count;
    uint32_t reserved;
    int64_t euro_cents;
} recon_transit_t;

typedef struct {
    uint32_t lines;
    uint32_t entries;
    int64_t lines_cents;
    int64_t entries_cents;
    uint32_t first_line;
    uint32_t first_entry;
} recon_open_t;

_Static_assert(sizeof(recon_member_t) == 72, "the member payloads are 72 bytes");
_Static_assert(offsetof(recon_member_t, kind) == 4, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, reason) == 5, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, undocumented) == 6, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, note_len) == 7, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, ref) == 8, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, person) == 12, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, night) == 16, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, payee) == 20, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, amount_cents) == 24, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, decided_utc) == 32, "recon_member_t has no implicit padding");
_Static_assert(offsetof(recon_member_t, reserved) == 40, "recon_member_t has no implicit padding");
_Static_assert(sizeof(recon_dissolve_t) == 24, "the dissolve payloads are 24 bytes");
_Static_assert(offsetof(recon_dissolve_t, person) == 4, "recon_dissolve_t has no implicit padding");
_Static_assert(offsetof(recon_dissolve_t, decided_utc) == 8, "recon_dissolve_t has no implicit padding");
_Static_assert(offsetof(recon_dissolve_t, reason_len) == 16, "recon_dissolve_t has no implicit padding");
_Static_assert(offsetof(recon_dissolve_t, reserved) == 17, "recon_dissolve_t has no implicit padding");
_Static_assert(sizeof(recon_rejected_t) == 16, "RECON_REJECTED payload is 16 bytes");
_Static_assert(offsetof(recon_rejected_t, ref) == 4, "recon_rejected_t has no implicit padding");
_Static_assert(offsetof(recon_rejected_t, command) == 8, "recon_rejected_t has no implicit padding");
_Static_assert(offsetof(recon_rejected_t, reason) == 10, "recon_rejected_t has no implicit padding");
_Static_assert(offsetof(recon_rejected_t, kind) == 11, "recon_rejected_t has no implicit padding");
_Static_assert(offsetof(recon_rejected_t, reserved) == 12, "recon_rejected_t has no implicit padding");
_Static_assert(sizeof(recon_match_t) == 32, "a match record is 32 bytes");
_Static_assert(offsetof(recon_match_t, n_members) == 4, "recon_match_t has no implicit padding");
_Static_assert(offsetof(recon_match_t, flags) == 6, "recon_match_t has no implicit padding");
_Static_assert(offsetof(recon_match_t, sum_cents) == 8, "recon_match_t has no implicit padding");
_Static_assert(offsetof(recon_match_t, first) == 16, "recon_match_t has no implicit padding");
_Static_assert(offsetof(recon_match_t, last) == 20, "recon_match_t has no implicit padding");
_Static_assert(offsetof(recon_match_t, opened_by) == 24, "recon_match_t has no implicit padding");
_Static_assert(offsetof(recon_match_t, dissolved_by) == 28, "recon_match_t has no implicit padding");
_Static_assert(sizeof(recon_member_rec_t) == 40, "a member record is 40 bytes");
_Static_assert(offsetof(recon_member_rec_t, next) == 4, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, ref) == 8, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, night) == 12, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, payee) == 16, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, decided_by) == 20, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, amount_cents) == 24, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, kind) == 32, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, flags) == 35, "recon_member_rec_t has no implicit padding");
_Static_assert(offsetof(recon_member_rec_t, reserved) == 36, "recon_member_rec_t has no implicit padding");
_Static_assert(sizeof(recon_month_t) == 8, "a month row is 8 bytes");
_Static_assert(BANKBOOK_LINES_CAP + LEDGER_ENTRIES_CAP + INVOICES_CAP + PAYREQ_CAP == 32768,
               "the allocation tables hold 32,768 subjects");
_Static_assert(offsetof(recon_slice_t, members) == 524288, "recon_slice_t has no implicit padding");
_Static_assert(offsetof(recon_slice_t, line_allocated) == 2162688, "recon_slice_t has no implicit padding");
_Static_assert(offsetof(recon_slice_t, line_unbalanced) == 2424832, "recon_slice_t has no implicit padding");
_Static_assert(offsetof(recon_slice_t, months) == 2457600, "recon_slice_t has no implicit padding");
_Static_assert(offsetof(recon_slice_t, refs) == 2459520, "recon_slice_t has no implicit padding");
_Static_assert(offsetof(recon_slice_t, pool) == 2721664, "recon_slice_t has no implicit padding");
_Static_assert(offsetof(recon_slice_t, n_matches) == 3245952, "recon_slice_t has no implicit padding");
_Static_assert(sizeof(recon_slice_t) == 3245984, "the recon slice is 3,245,984 bytes");
_Static_assert(sizeof(recon_transit_t) == 16, "recon_transit_t has no implicit padding");
_Static_assert(sizeof(recon_open_t) == 32, "recon_open_t has no implicit padding");
_Static_assert(offsetof(recon_open_t, lines_cents) == 8, "recon_open_t has no implicit padding");
_Static_assert(offsetof(recon_open_t, first_line) == 24, "recon_open_t has no implicit padding");
_Static_assert(RECON_MEMBERS_CAP < UINT32_MAX, "a member index plus one fits 32 bits");
_Static_assert(RECON_MATCH_MEMBERS_MAX <= UINT16_MAX, "a member count fits 16 bits");
_Static_assert(RECON_SUBJECT_MATCHES_MAX <= UINT8_MAX, "an unbalanced count fits 8 bits");
_Static_assert(RECON_NOTE_MAX <= UINT8_MAX, "a note length fits 8 bits");
_Static_assert(RECON_ADD_MEMBER == 0x1010, "recon commands are 0x1010..0x1012");
_Static_assert(RECON_PUT_TEXT == 0x1012, "recon commands are 0x1010..0x1012");
_Static_assert(RECON_MEMBER_ADDED == 0x1050, "recon facts are 0x1050..0x1053");
_Static_assert(RECON_REJECTED == 0x1053, "recon facts are 0x1050..0x1053");
_Static_assert(RECON_SLICE == 57, "RECON_SLICE is CLUB_SLICE_BOOKS + 1");

extern const ev_type_t recon_types[];
extern const size_t recon_n_types;
extern const club_module_t recon_module;

void recon_fold(void *slice, const ev_t *event);
void recon_react(const void *const *slices, const ev_t *event, rx_emit_t *out);

const recon_match_t *recon_match(const recon_slice_t *slice, uint32_t match);
size_t recon_members(const recon_slice_t *slice, uint32_t match, const recon_member_rec_t **out, size_t cap);
int64_t recon_line_allocated(const recon_slice_t *slice, uint32_t line);
int64_t recon_cash_allocated(const recon_slice_t *slice, uint32_t entry);
int64_t recon_invoice_allocated(const recon_slice_t *slice, uint32_t invoice);
int64_t recon_request_allocated(const recon_slice_t *slice, uint32_t request);
bool recon_line_matched(const recon_slice_t *recon, const bankbook_slice_t *bankbook, uint32_t line);
bool recon_cash_matched(const recon_slice_t *recon, const ledger_slice_t *ledger, uint32_t entry);
bool recon_transit(const recon_slice_t *recon, const bankbook_slice_t *bankbook, const ledger_slice_t *ledger,
                   int32_t month_day, recon_transit_t *out);
size_t recon_matches_of(const recon_slice_t *slice, uint8_t kind, uint32_t ref, uint32_t *out, size_t cap);
uint32_t recon_month_unbalanced(const recon_slice_t *slice, int32_t month_day);
bool recon_month_open_money(const recon_slice_t *recon, const bankbook_slice_t *bankbook, const ledger_slice_t *ledger,
                            int32_t month_day, recon_open_t *out);
bool recon_reason_sum(const recon_slice_t *recon, int32_t month_day, uint8_t reason, uint8_t undocumented,
                      int64_t *sum);
core_str_t recon_text(const recon_slice_t *slice, uint32_t match, uint8_t field);

core_str_t recon_kind_name(uint8_t kind);
bool recon_kind_from_name(core_str_t name, uint8_t *kind);
core_str_t recon_reason_name(uint8_t reason);
bool recon_reason_from_name(core_str_t name, uint8_t *reason);
core_str_t recon_undocumented_name(uint8_t undocumented);
bool recon_undocumented_from_name(core_str_t name, uint8_t *undocumented);
#endif
