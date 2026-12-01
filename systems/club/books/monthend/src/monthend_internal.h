#ifndef MONTHEND_SRC_INTERNAL_H
#define MONTHEND_SRC_INTERNAL_H

#include "systems/club/books/monthend/monthend.h"

enum { MONTHEND_VALID = 0 };

const ev_type_t *monthend_row(uint16_t type_id);
bool monthend_all_zero(const void *bytes, size_t count);
int32_t monthend_local_day(int64_t utc);
size_t monthend_text_len(const char *text, size_t capacity);

uint8_t monthend_mark_problem(const monthend_mark_t *mark);
uint8_t monthend_close_problem(const monthend_close_t *closing);
uint8_t monthend_reopen_problem(const monthend_reopen_t *reopen);
bool monthend_class_ok(const monthend_class_t *entry);
bool monthend_close_in_time(const monthend_close_t *closing);

uint32_t monthend_months_used(const monthend_slice_t *slice);
uint32_t monthend_marks_used(const monthend_slice_t *slice);
uint32_t monthend_classes_used(const monthend_slice_t *slice);
uint32_t monthend_month_at(const monthend_slice_t *slice, int32_t month_day);
uint32_t monthend_mark_at(const monthend_slice_t *slice, const monthend_mark_t *key);
uint32_t monthend_class_at(const monthend_slice_t *slice, const char eik[MONTHEND_EIK_BYTES]);
bool monthend_same_mark_key(const monthend_mark_t *left, const monthend_mark_t *right);

void monthend_fold_mark(monthend_slice_t *slice, const ev_t *event);
void monthend_fold_class(monthend_slice_t *slice, const ev_t *event);
void monthend_count_rejected(monthend_slice_t *slice);

void monthend_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void monthend_refuse(rx_emit_t *out, const ev_t *command, int32_t month_day, uint8_t reason, uint8_t item);
void monthend_react_mark(const monthend_slice_t *slice, const ev_t *command, rx_emit_t *out);
#endif
