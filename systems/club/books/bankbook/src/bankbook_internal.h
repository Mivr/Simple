#ifndef BANKBOOK_SRC_INTERNAL_H
#define BANKBOOK_SRC_INTERNAL_H

#include "systems/club/books/bankbook/bankbook.h"
#include "systems/club/books/monthend/monthend.h"

enum { BANKBOOK_VALID = 0, BANKBOOK_NOTHING = 0xFF };

const ev_type_t *bankbook_row(uint16_t type_id);
bool bankbook_all_zero(const void *bytes, size_t count);
bool bankbook_day_ok(int32_t day);
bool bankbook_within(int64_t value, int64_t limit);
bool bankbook_active_on(const bankbook_account_t *account, int32_t day);
bool bankbook_months_closed(const monthend_slice_t *monthend, int32_t from_day, int32_t to_day);

uint32_t bankbook_accounts_used(const bankbook_slice_t *slice);
uint32_t bankbook_statements_used(const bankbook_slice_t *slice);
uint32_t bankbook_lines_used(const bankbook_slice_t *slice);
uint32_t bankbook_pool_used(const bankbook_slice_t *slice);
const bankbook_line_rec_t *bankbook_line_rec(const bankbook_slice_t *slice, uint32_t line);
bool bankbook_ref_complete(const bankbook_text_ref_t *ref);
textparts_state_t bankbook_ref_state(const bankbook_text_ref_t *ref);

uint8_t bankbook_account_problem(const bankbook_account_t *account);
uint8_t bankbook_statement_problem(const bankbook_statement_t *statement);
uint8_t bankbook_line_problem(const bankbook_line_t *line);
uint8_t bankbook_void_problem(const bankbook_void_t *decision);
bool bankbook_part_fields_ok(const textparts_part_t *part);

void bankbook_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void bankbook_refuse(rx_emit_t *out, const ev_t *command, const bankbook_rejected_t *rejected);
void bankbook_refuse_id(rx_emit_t *out, const ev_t *command, uint32_t id, int32_t day, uint8_t reason);

void bankbook_react_account(const bankbook_slice_t *slice, const ev_t *command, rx_emit_t *out);
void bankbook_react_statement(const bankbook_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                              rx_emit_t *out);
void bankbook_react_line(const bankbook_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                         rx_emit_t *out);
void bankbook_react_text(const bankbook_slice_t *slice, const ev_t *command, rx_emit_t *out);
void bankbook_react_void(const bankbook_slice_t *slice, const monthend_slice_t *monthend, const ev_t *command,
                         rx_emit_t *out);

void bankbook_fold_text(bankbook_slice_t *slice, const ev_t *event);
void bankbook_fold_voided(bankbook_slice_t *slice, const ev_t *event);
void bankbook_count_rejected(bankbook_slice_t *slice);
#endif
