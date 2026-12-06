#ifndef LIB_RT_EVCAT_SRC_EVCAT_INTERNAL_H
#define LIB_RT_EVCAT_SRC_EVCAT_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

typedef enum evcat_form {
    EVCAT_FORM_ALONE = 0,
    EVCAT_FORM_RUNTIME,
    EVCAT_FORM_SUBSYSTEM,
    EVCAT_FORM_FOREIGN,
    EVCAT_FORM_LIBRARY
} evcat_form;

typedef struct evcat_place {
    const ev_catalog *catalog;
    const char *prefix;
    size_t prefix_bytes;
    evcat_form form;
    uint16_t index;
} evcat_place;

typedef struct evcat_line {
    char text[EVCAT_LOCK_LINE_BYTES];
    size_t used;
    bool fits;
} evcat_line;

typedef struct evcat_span {
    uint64_t start;
    uint64_t bytes;
    uint32_t size;
} evcat_span;

enum { EVCAT_LOCK_MAX_TOKENS = 5 };

typedef struct evcat_token {
    const uint8_t *bytes;
    size_t len;
} evcat_token;

typedef struct evcat_tokens {
    evcat_token tokens[EVCAT_LOCK_MAX_TOKENS];
    uint32_t count;
} evcat_tokens;

typedef evcat_rc (*evcat_field_rule)(const ev_field *fields, uint16_t index, bool in_tail);

uint32_t evcat_scalar_bytes(ev_scalar scalar);
bool evcat_scalar_signed(ev_scalar scalar);
const char *evcat_scalar_name(ev_scalar scalar);
size_t evcat_name_bytes(const char *name);
uint32_t evcat_name_words(const char *name);
size_t evcat_first_word_bytes(const char *name);
bool evcat_same_name(const char *left, const char *right);
bool evcat_has_prefix(const char *name, const evcat_place *place);

evcat_rc evcat_entry_rules(const ev_entry *entry, const evcat_place *place, evcat_report *report);
evcat_rc evcat_each_field(const ev_entry *entry, evcat_field_rule rule, evcat_report *report);
evcat_rc evcat_field_name_rule(const ev_field *fields, uint16_t index, bool in_tail);
evcat_rc evcat_field_scalar_rule(const ev_field *fields, uint16_t index, bool in_tail);
evcat_rc evcat_field_alignment_rule(const ev_field *fields, uint16_t index, bool in_tail);
evcat_rc evcat_field_role_rule(const ev_field *fields, uint16_t index, bool in_tail);
evcat_rc evcat_field_range_rule(const ev_field *fields, uint16_t index, bool in_tail);
evcat_rc evcat_padding_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report);
evcat_rc evcat_tail_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report);
evcat_rc evcat_library_rule(const ev_entry *entry, const evcat_place *place, evcat_report *report);
void evcat_report_set(evcat_report *report, evcat_rc result, uint16_t field, bool in_tail);

void evcat_line_start(evcat_line *line);
void evcat_line_bytes(evcat_line *line, const char *text, size_t bytes);
void evcat_line_text(evcat_line *line, const char *text);
void evcat_line_unsigned(evcat_line *line, uint64_t value);
void evcat_line_signed(evcat_line *line, int64_t value);
void evcat_line_hex(evcat_line *line, const uint8_t *bytes, size_t count);
bool evcat_canonical_line(const ev_entry *entry, uint32_t index, evcat_line *line);
uint32_t evcat_range_count(const ev_entry *entry);
bool evcat_range_line(const ev_entry *entry, uint32_t index, evcat_line *line);
bool evcat_entry_line(const ev_entry *entry, uint16_t index, evcat_line *line);
bool evcat_first_line(const ev_catalog *catalog, evcat_line *line);
bool evcat_head_line(const ev_catalog *catalog, uint16_t length, evcat_line *line);

bool evcat_split_tokens(const uint8_t *bytes, size_t len, evcat_tokens *tokens);
bool evcat_token_is(const evcat_token *token, const char *word);
bool evcat_token_unsigned(const evcat_token *token, uint64_t limit, uint64_t *value);
bool evcat_token_signed(const evcat_token *token);
bool evcat_token_hex(const evcat_token *token);
bool evcat_token_name(const evcat_token *token);
bool evcat_token_names(const evcat_token *token, const char *name);
bool evcat_line_holds(const evcat_line *line, const uint8_t *bytes, size_t len);
bool evcat_line_length(const uint8_t *text, size_t remaining, size_t *len);

bool evcat_field_span(const ev_field *field, uint64_t base, uint64_t limit, evcat_span *span);
uint64_t evcat_load_unsigned(const unsigned char *element, uint32_t size);
int64_t evcat_load_signed(const unsigned char *element, uint32_t size);
bool evcat_lists_present(const ev_entry *entry);
bool evcat_payload_present(const ev_entry *entry, const unsigned char *payload, uint32_t len);
uint64_t evcat_record_count(const ev_entry *entry, uint32_t len);

#endif
