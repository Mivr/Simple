#ifndef LIB_VIEW_ARGTEXT_SRC_ARGTEXT_INTERNAL_H
#define LIB_VIEW_ARGTEXT_SRC_ARGTEXT_INTERNAL_H

#include "lib/base/core/buf.h"
#include "lib/view/argtext/argtext.h"

enum { ARGTEXT_FIRST_PRINTABLE = 0x20, ARGTEXT_DELETE = 0x7F, ARGTEXT_NOT_HEX = 16, ARGTEXT_BUILT_BYTES = 320 };

typedef bool (*argtext_shape)(core_str_t text);

args_rc argtext_shaped(args_reader *reader, const args_field *field, core_str_t *value, argtext_shape shape);
args_rc argtext_text_member(args_reader *reader, const args_field *field, const void *out, core_str_t *text);
args_rc argtext_refuse(args_reader *reader, const args_field *field);
args_rc argtext_broken(args_reader *reader);
void argtext_put(core_buf_t *text, const char *piece);
args_rc argtext_fail_built(args_reader *reader, const core_buf_t *text);
bool argtext_length_within(size_t length, const args_field *field);
bool argtext_printable_bytes(core_str_t text);
bool argtext_control_byte(char byte);
bool argtext_digit(char symbol);
bool argtext_hex_pair(const char *pair, uint8_t *byte);
bool argtext_uuid_parse(core_str_t text, uint8_t bytes[ARGTEXT_UUID_BYTES]);
bool argtext_hex_parse(core_str_t text, uint8_t bytes[ARGTEXT_UUID_BYTES]);

#endif
