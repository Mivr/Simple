#ifndef LIB_VIEW_ARGPICK_SRC_ARGPICK_INTERNAL_H
#define LIB_VIEW_ARGPICK_SRC_ARGPICK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/argpick/argpick.h"

typedef bool (*argpick_same)(core_str_t given, const char *word);

args_rc argpick_broken(args_reader *reader);
args_rc argpick_refuse(args_reader *reader, const args_field *field);
args_rc argpick_wrong(args_reader *reader, const args_field *field);
args_rc argpick_member(args_reader *reader, const args_field *field, const void *value, const json_value_t **member);
args_rc argpick_text(args_reader *reader, const args_field *field, const void *value, core_str_t *text);
void argpick_put(core_buf_t *text, const char *literal);
void argpick_tell(args_reader *reader, const args_keys *table, core_str_t given, const char *after);
void argpick_tell_unknown(args_reader *reader, const args_field *field, const args_keys *table, core_str_t given);
bool argpick_fits(uint64_t number, const args_field *field);
bool argpick_fits_signed(int64_t number, const args_field *field);
bool argpick_all_digits(core_str_t text);
bool argpick_digits(core_str_t text, size_t most, uint64_t limit, uint64_t *number);
bool argpick_whole(const json_value_t *member, size_t most, uint64_t *number);
bool argpick_cents(const json_value_t *member, int64_t *cents);
bool argpick_rate(const json_value_t *member, int64_t *hundredths);
bool argpick_exact(core_str_t given, const char *word);
bool argpick_find(const args_keys *table, core_str_t given, argpick_same same, uint8_t *index);
void *argpick_room(args_reader *reader, size_t count, size_t size, size_t align);

#endif
