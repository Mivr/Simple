#ifndef BOOKTOOL_SRC_MATCH_H
#define BOOKTOOL_SRC_MATCH_H

#include "systems/club/books/booktool/src/booktool_internal.h"

enum {
    BOOKTOOL_PLAN_MAX = RECON_MATCH_MEMBERS_MAX,
    BOOKTOOL_KEPT_AT = BOOKTOOL_PLAN_MAX,
    BOOKTOOL_KEPT_MAX = BOOKTOOL_PAGE_LINES - BOOKTOOL_PLAN_MAX,
    BOOKTOOL_LINE_IDS_MAX = 16,
    BOOKTOOL_CASH_IDS_MAX = 16,
    BOOKTOOL_INVOICE_IDS_MAX = 16,
    BOOKTOOL_REQUEST_IDS_MAX = 4,
    BOOKTOOL_MONEY_MAX = BOOKTOOL_LINE_IDS_MAX + BOOKTOOL_CASH_IDS_MAX,
    BOOKTOOL_RANGE_DAYS = 62,
    BOOKTOOL_APPLY_MAX = 200,
    BOOKTOOL_CANDIDATES_MAX = 4,
    BOOKTOOL_NEAR_DAYS = 3,
    BOOKTOOL_REQUEST_DAYS = 30,
    BOOKTOOL_FEE_ROW_CENTS = 500,
    BOOKTOOL_IBAN_INVOICES_MAX = 16,
    BOOKTOOL_LINKED_MAX = RECON_MATCH_MEMBERS_MAX - 1,
    BOOKTOOL_ALLOCATION_UNITS = 1000000,
    BOOKTOOL_KEY_BYTES = 24,
    BOOKTOOL_ID_DIGITS_MAX = 9
};

_Static_assert(BOOKTOOL_KEPT_MAX >= BOOKTOOL_APPLY_MAX, "every applied suggestion keeps its outcome in the context");
_Static_assert(BOOKTOOL_KEPT_MAX >= BOOKTOOL_MONEY_MAX, "every match made with each keeps its id");
_Static_assert(RECON_SUBJECT_MATCHES_MAX >= BOOKTOOL_APPLY_MAX, "every certain suggestion applied is kept");

typedef enum { BOOKTOOL_FROM_BANK, BOOKTOOL_FROM_CASH } booktool_from_t;

typedef enum { BOOKTOOL_SHOW_UNMATCHED, BOOKTOOL_SHOW_MATCHED, BOOKTOOL_SHOW_ALL } booktool_show_t;

typedef enum {
    BOOKTOOL_NOTE_NONE,
    BOOKTOOL_NOTE_BANK,
    BOOKTOOL_NOTE_CASH,
    BOOKTOOL_NOTE_PAID,
    BOOKTOOL_NOTE_WARNED,
    BOOKTOOL_NOTE_REMOVED
} booktool_note_t;

typedef enum {
    BOOKTOOL_FAIL_NONE,
    BOOKTOOL_FAIL_CLOSED,
    BOOKTOOL_FAIL_HELD,
    BOOKTOOL_FAIL_VOIDED,
    BOOKTOOL_FAIL_UNUSABLE,
    BOOKTOOL_FAIL_CANCELLED,
    BOOKTOOL_FAIL_OVER,
    BOOKTOOL_FAIL_SIGN,
    BOOKTOOL_FAIL_SPAN,
    BOOKTOOL_FAIL_UNBALANCED,
    BOOKTOOL_FAIL_NIGHT,
    BOOKTOOL_FAIL_PAYEE,
    BOOKTOOL_FAIL_NOTE,
    BOOKTOOL_FAIL_NOTHING_TO_BALANCE,
    BOOKTOOL_FAIL_REJECTED,
    BOOKTOOL_FAIL_NOT_RECORDED,
    BOOKTOOL_FAIL_INCOMPLETE
} booktool_fail_t;

typedef struct {
    uint8_t reason;
    uint8_t undocumented;
    int32_t night;
    uint32_t payee;
    core_str_t note;
} booktool_why_t;

typedef struct {
    size_t n_members;
    booktool_why_t why;
    const json_value_t *amounts;
} booktool_plan_t;

typedef struct {
    booktool_plan_t plan;
    bool each;
    const json_value_t *line_ids;
    const json_value_t *cash_ids;
} booktool_query_t;

typedef struct {
    uint8_t kind;
    uint8_t member;
    uint8_t reason;
    uint32_t match;
} booktool_failure_t;

typedef struct {
    int32_t from_day;
    int32_t to_day;
    int32_t month;
    uint8_t account;
    uint8_t source;
    uint8_t show;
    uint32_t offset;
} booktool_range_t;

typedef struct {
    int32_t night;
    uint32_t entry;
} booktool_cash_at_t;

typedef struct {
    uint8_t rule;
    uint8_t kind;
    uint8_t reason;
    uint8_t undocumented;
    bool certain;
    bool transit;
    uint8_t n_refs;
    int32_t night;
    uint32_t refs[BOOKTOOL_CANDIDATES_MAX];
} booktool_candidate_t;

typedef struct {
    size_t skip;
    size_t written;
    size_t position;
    booktool_cash_at_t cash;
    bool fetched_all;
} booktool_items_t;

typedef struct {
    uint32_t item;
    uint8_t source;
    size_t n_candidates;
    booktool_candidate_t candidates[BOOKTOOL_CANDIDATES_MAX];
} booktool_item_t;

void booktool_plan_reset(booktool_plan_t *plan);
bool booktool_plan_add(const booktool_run_t *run, booktool_plan_t *plan, uint8_t kind, uint32_t ref);
uint8_t booktool_member_kind(const booktool_run_t *run, size_t member);
uint32_t booktool_member_ref(const booktool_run_t *run, size_t member);
void booktool_member_mark(const booktool_run_t *run, size_t member, uint8_t note, uint8_t code);
uint8_t booktool_member_note(const booktool_run_t *run, size_t member);
uint8_t booktool_member_code(const booktool_run_t *run, size_t member);
bool booktool_is_money(uint8_t kind);
int32_t booktool_money_day(const booktool_run_t *run, uint8_t kind, uint32_t ref);
int64_t booktool_open(const booktool_run_t *run, uint8_t kind, uint32_t ref);
int64_t booktool_reason_sign(uint8_t reason);
bool booktool_given(const booktool_plan_t *plan, uint8_t kind, uint32_t ref, int64_t *cents);
int64_t booktool_allocation(const booktool_run_t *run, const booktool_plan_t *plan, size_t member);
int64_t booktool_money_sum(const booktool_run_t *run, const booktool_plan_t *plan);
int64_t booktool_explained_sum(const booktool_run_t *run, const booktool_plan_t *plan);
uint32_t booktool_first_match_of(const booktool_run_t *run, uint8_t kind, uint32_t ref);

booktool_failure_t booktool_check(const booktool_run_t *run, const booktool_plan_t *plan);
booktool_failure_t booktool_commit(booktool_run_t *run, const booktool_plan_t *plan, bool *note_ok);
void booktool_link(booktool_run_t *run, const booktool_plan_t *plan, uint32_t match);
void booktool_put_failure(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                          const booktool_failure_t *failure);
bool booktool_refuse_failure(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                             const booktool_failure_t *failure);
void booktool_put_recon_words(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan,
                              const booktool_failure_t *failure);
void booktool_put_item(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref);
void booktool_put_why(core_buf_t *text, const booktool_run_t *run, const booktool_why_t *why);
void booktool_put_notes(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan);
void booktool_put_warnings(core_buf_t *text, const booktool_run_t *run, const booktool_plan_t *plan);
void booktool_put_signed_money(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref);

void booktool_put_bank_line(core_buf_t *text, const booktool_run_t *run, uint32_t line);
void booktool_put_cash_line(core_buf_t *text, const booktool_run_t *run, uint32_t entry);
void booktool_put_invoice_line(core_buf_t *text, const booktool_run_t *run, uint32_t invoice);
void booktool_put_request_line(core_buf_t *text, const booktool_run_t *run, uint32_t request);
void booktool_put_reason_line(core_buf_t *text, const booktool_run_t *run, const recon_member_rec_t *member);
void booktool_put_person(core_buf_t *text, const booktool_run_t *run, uint32_t person);
void booktool_put_euro(core_buf_t *text, int64_t cents);
void booktool_put_money_line(core_buf_t *text, const booktool_run_t *run, uint8_t kind, uint32_t ref);
bool booktool_settled(const booktool_run_t *run, uint8_t kind, uint32_t ref);
bool booktool_voided(const booktool_run_t *run, uint8_t kind, uint32_t ref);
bool booktool_in_transit(const booktool_run_t *run, uint32_t match);
int64_t booktool_line_euro(const booktool_run_t *run, uint32_t line);
int64_t booktool_cash_signed(const booktool_run_t *run, uint32_t entry);
int64_t booktool_magnitude(int64_t value);

bool booktool_matching(const booktool_run_t *run, core_buf_t *text);
bool booktool_read_match(const booktool_run_t *run, const json_value_t *args, booktool_query_t *query,
                         core_buf_t *text);
bool booktool_read_why(const booktool_run_t *run, const json_value_t *args, booktool_why_t *why, core_buf_t *text);
bool booktool_why_rules(const json_value_t *args, const booktool_why_t *why, core_buf_t *text);
booktool_arg_t booktool_arg_choice(const json_value_t *args, const char *name, const char *const *words,
                                   size_t n_words, uint8_t *chosen);
bool booktool_put_bad_choice(core_buf_t *text, const char *message);
bool booktool_read_range(const booktool_run_t *run, const json_value_t *args, booktool_range_t *range,
                         core_buf_t *text);
bool booktool_read_month_only(const booktool_run_t *run, const json_value_t *args, booktool_range_t *range,
                              core_buf_t *text);
int32_t booktool_previous_month(const booktool_run_t *run);
void booktool_put_range(core_buf_t *text, const booktool_range_t *range);
void booktool_put_of_label(core_buf_t *text, const booktool_run_t *run, uint8_t account);
bool booktool_cut(core_buf_t *text, size_t mark);
void booktool_put_not_shown(core_buf_t *text, size_t not_shown, size_t next_offset);
bool booktool_next_cash(const booktool_run_t *run, int32_t from_day, int32_t to_day, booktool_cash_at_t *at);

bool booktool_find_candidates(const booktool_run_t *run, booktool_item_t *item);
bool booktool_bank_rules(const booktool_run_t *run, booktool_item_t *item);
bool booktool_invoice_rules(const booktool_run_t *run, booktool_item_t *item);
bool booktool_cash_rules(const booktool_run_t *run, booktool_item_t *item);
bool booktool_item_certain(const booktool_item_t *item);
void booktool_put_candidate(core_buf_t *text, const booktool_run_t *run, const booktool_item_t *item,
                            const booktool_candidate_t *candidate);
void booktool_put_rule(core_buf_t *text, const booktool_run_t *run, const booktool_item_t *item,
                       const booktool_candidate_t *candidate);
bool booktool_plan_candidate(const booktool_run_t *run, const booktool_item_t *item,
                             const booktool_candidate_t *candidate, booktool_plan_t *plan);
size_t booktool_linked_invoices(const booktool_run_t *run, uint32_t entry, uint32_t *out, size_t cap);
void booktool_items_start(booktool_items_t *items);
bool booktool_next_item(const booktool_run_t *run, const booktool_range_t *range, booktool_items_t *items,
                        booktool_item_t *item);
#endif
