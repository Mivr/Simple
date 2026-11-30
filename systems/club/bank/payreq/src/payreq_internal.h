#ifndef PAYREQ_SRC_INTERNAL_H
#define PAYREQ_SRC_INTERNAL_H

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/notify/alerts/alerts.h"

enum { PAYREQ_VALID = 0 };

const ev_type_t *payreq_row(uint16_t type_id);
bool payreq_all_zero(const void *bytes, size_t count);
uint32_t payreq_used(const payreq_slice_t *slice);

uint8_t payreq_request_problem(const payreq_request_t *request);
uint8_t payreq_paid_fields_problem(const payreq_paid_t *paid);
bool payreq_paid_date_ok(const payreq_paid_t *paid);
bool payreq_owner_request(const textparts_part_t *part, uint32_t *request);
uint16_t payreq_reason_room(const payreq_text_t *text);

void payreq_append(rx_emit_t *out, const ev_t *input, ev_t *event);
void payreq_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void payreq_refuse(rx_emit_t *out, const ev_t *command, uint32_t request, uint8_t reason);
void payreq_react_reason(const payreq_slice_t *slice, const payreq_texts_t *texts, const ev_t *command,
                         rx_emit_t *out);
#endif
