#ifndef RECON_SRC_INTERNAL_H
#define RECON_SRC_INTERNAL_H

#include "systems/club/books/monthend/monthend.h"
#include "systems/club/books/recon/recon.h"

enum { RECON_VALID = 0, RECON_NOTHING = 0xFF, RECON_UNBALANCED_MAX = 255 };

typedef enum { RECON_SIGN_PLUS = 1, RECON_SIGN_MINUS = 2, RECON_SIGN_ZERO = 3, RECON_SIGN_EITHER = 4 } recon_sign_t;

static const int64_t RECON_AMOUNT_MAX_CENTS = 10000000000;

typedef struct {
    const recon_slice_t *recon;
    const bankbook_slice_t *bankbook;
    const ledger_slice_t *ledger;
    const invoices_slice_t *invoices;
    const payreq_slice_t *payreq;
    const monthend_slice_t *monthend;
} recon_reads_t;

typedef struct {
    int64_t bound;
    int32_t day;
    uint8_t sign;
    bool usable;
    bool bounded;
    bool correction;
} recon_subject_t;

const ev_type_t *recon_row(uint16_t type_id);
bool recon_all_zero(const void *bytes, size_t count);
bool recon_day_ok(int32_t day);
bool recon_is_money(uint8_t kind);
bool recon_is_subject(uint8_t kind);
uint32_t recon_subject_cap(uint8_t kind);
uint32_t recon_matches_used(const recon_slice_t *slice);
uint32_t recon_members_used(const recon_slice_t *slice);
uint32_t recon_pool_used(const recon_slice_t *slice);
uint32_t recon_months_used(const recon_slice_t *slice);
bool recon_live(const recon_match_t *match);
uint32_t recon_member_after(const recon_slice_t *slice, uint32_t index);
bool recon_same_subject(const recon_member_rec_t *held, const recon_member_t *member);
bool recon_holds(const recon_slice_t *slice, uint32_t match, const recon_member_t *member);
textparts_state_t recon_ref_state(const bankbook_text_ref_t *ref);
bool recon_ref_complete(const bankbook_text_ref_t *ref);
int64_t recon_allocated_of(const recon_slice_t *slice, uint8_t kind, uint32_t ref);
const recon_month_t *recon_month_row(const recon_slice_t *slice, int32_t month_day);

uint8_t recon_member_problem(const recon_member_t *member);
uint8_t recon_dissolve_problem(const recon_dissolve_t *decision);
bool recon_part_fields_ok(const textparts_part_t *part);

bool recon_subject_exists(const recon_reads_t *reads, uint8_t kind, uint32_t ref);
void recon_subject_view(const recon_reads_t *reads, const recon_member_t *member, recon_subject_t *view);
bool recon_money_is_correction(const recon_reads_t *reads, const recon_member_rec_t *member);
bool recon_match_touches_closed(const recon_reads_t *reads, uint32_t match);
uint32_t recon_live_holders(const recon_slice_t *slice, uint8_t kind, uint32_t ref);

void recon_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void recon_refuse(rx_emit_t *out, const ev_t *command, const recon_rejected_t *rejected);

void recon_react_member(const recon_reads_t *reads, const ev_t *command, rx_emit_t *out);
void recon_react_dissolve(const recon_reads_t *reads, const ev_t *command, rx_emit_t *out);
void recon_react_text(const recon_slice_t *slice, const ev_t *command, rx_emit_t *out);

void recon_fold_member(recon_slice_t *slice, const ev_t *event);
void recon_fold_dissolved(recon_slice_t *slice, const ev_t *event);
void recon_fold_text(recon_slice_t *slice, const ev_t *event);
void recon_count_rejected(recon_slice_t *slice);
void recon_mark(recon_slice_t *slice, uint32_t match, bool unbalanced);
void recon_declare(recon_slice_t *slice, uint32_t match, uint8_t field, uint8_t length);
#endif
