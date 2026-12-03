#ifndef SYSTEMS_MONEY_BOOKS_RECON_SRC_RECON_PART_H
#define SYSTEMS_MONEY_BOOKS_RECON_SRC_RECON_PART_H

#include "systems/money/books/recon/recon.h"

enum { RECON_UNBALANCED_MAX = 255, RECON_PRINTABLE_FIRST = 0x20, RECON_DELETE = 0x7F };

enum { RECON_SIGN_PLUS = 1, RECON_SIGN_MINUS = 2, RECON_SIGN_ZERO = 3, RECON_SIGN_EITHER = 4 };

static const int64_t RECON_AMOUNT_MAX_CENTS = 10000000000;

typedef struct {
    int64_t bound;
    int32_t day;
    uint8_t sign;
    bool usable;
    bool bounded;
    bool correction;
} recon_subject;

typedef struct {
    uint32_t match;
    uint16_t length;
    uint8_t field;
    uint8_t missing;
} recon_told;

typedef struct {
    const recon_reads *reads;
    const recon_draft *draft;
} recon_plan;

bool recon_all_zero(const void *bytes, size_t count);
bool recon_printable(core_str_t text);
bool recon_reads_ready(const recon_reads *reads);
bool recon_day_ok(int32_t day);
bool recon_is_money(uint8_t kind);
bool recon_is_subject(uint8_t kind);
uint32_t recon_subject_cap(uint8_t kind);
uint32_t recon_matches_used(const recon_matches *book);
uint32_t recon_members_used(const recon_matches *book);
uint32_t recon_pool_used(const recon_matches *book);
uint32_t recon_months_used(const recon_matches *book);
bool recon_live(const recon_match *match);
uint32_t recon_member_after(const recon_matches *book, uint32_t index);
bool recon_same_subject(uint8_t kind, uint32_t ref, const books_recon_member_added *member);
bool recon_same_reason(const recon_member *held, const books_recon_member_added *member);
bool recon_holds(const recon_matches *book, uint32_t match, const books_recon_member_added *member);
bool recon_add_checked(int64_t base, int64_t amount, int64_t *sum);
int64_t recon_add_saturated(int64_t base, int64_t amount);
uint32_t recon_live_holders(const recon_matches *book, uint8_t kind, uint32_t ref);
const recon_text_ref *recon_text_ref_of(const recon_matches *book, uint32_t match, uint8_t field);

void recon_mark(recon_matches *book, uint32_t match, bool unbalanced);
void recon_keep_told(recon_matches *book, const recon_told *told, ev_bytes tail);
void recon_count_rejected(recon_matches *book);
void recon_count_refused(recon_matches *book);

uint8_t recon_member_fields(const recon_candidate *candidate);
uint8_t recon_dissolve_fields(const recon_dissolving *dissolving);
bool recon_subject_exists(const recon_reads *reads, const recon_candidate *candidate);
void recon_subject_view(const recon_reads *reads, const recon_candidate *candidate, recon_subject *view);
bool recon_money_is_correction(const recon_reads *reads, uint8_t kind, uint32_t ref);
bool recon_match_touches_closed(const recon_reads *reads, uint32_t match);

uint32_t recon_plan_matches_used(const recon_plan *plan);
uint32_t recon_plan_draft_count(const recon_plan *plan);
bool recon_plan_known(const recon_plan *plan, uint32_t match);
bool recon_plan_live(const recon_plan *plan, uint32_t match);
uint32_t recon_plan_members(const recon_plan *plan, uint32_t match);
int32_t recon_plan_month(const recon_plan *plan, uint32_t match);
bool recon_plan_holds(const recon_plan *plan, const books_recon_member_added *member);
bool recon_plan_note_taken(const recon_plan *plan, uint32_t match);
bool recon_plan_allocated(const recon_plan *plan, uint8_t kind, uint32_t ref, int64_t *sum);
uint32_t recon_plan_holders(const recon_plan *plan, uint8_t kind, uint32_t ref);
uint32_t recon_plan_pool_free(const recon_plan *plan);
bool recon_plan_holds_count_difference(const recon_plan *plan, uint32_t match);
bool recon_plan_money_all_corrections(const recon_plan *plan, uint32_t match);

#endif
