#ifndef PEOPLE_SRC_INTERNAL_H
#define PEOPLE_SRC_INTERNAL_H

#include "systems/club/people/people/people.h"

enum { PEOPLE_VALID = 0 };

core_str_t people_field(const char *field, size_t cap);
bool people_field_padded(const char *field, size_t cap);
core_str_t people_local_part(core_str_t email);
bool people_email_equal(core_str_t a, core_str_t b);
uint32_t people_holder(const people_slice_t *s, core_str_t email, uint32_t except);

void people_emit(rx_emit_t *out, const ev_t *command, uint16_t type, const void *payload, size_t n);
void people_reject(rx_emit_t *out, const ev_t *command, uint32_t person, uint32_t holder, uint8_t reason);
bool people_decoded(rx_emit_t *out, const ev_t *command, void *payload, size_t n);
void people_react_add(const people_slice_t *s, const ev_t *command, rx_emit_t *out);
#endif
