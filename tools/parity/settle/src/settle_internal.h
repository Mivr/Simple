#ifndef TOOLS_PARITY_SETTLE_SRC_SETTLE_INTERNAL_H
#define TOOLS_PARITY_SETTLE_SRC_SETTLE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/parity/settle/settle.h"

typedef struct settle_cursor {
    core_str_t text;
    size_t index;
} settle_cursor;

core_str_t settle_take_run(settle_cursor *walk, bool digits);
uint64_t settle_unit_of(size_t digits);
bool settle_datetime(settle_cursor *walk, int64_t *seconds);
bool settle_minute(settle_cursor *walk, int64_t *seconds);
bool settle_word_at(core_str_t line, uint32_t index, core_str_t *word);
bool settle_exchange_of(core_str_t text, settle_exchange *item);
void settle_write_entry(core_buf_t *out, core_str_t head, const settle_pair *pair);
void settle_write_leftover(core_buf_t *out, core_str_t head, core_str_t reason, const settle_pair *pair);
void settle_write_cut(core_buf_t *out, core_str_t case_id, const settle_pair *cut);
void settle_write_offsets(core_buf_t *out, core_str_t case_id, const settle_poll *poll);
void settle_write_repeat(core_buf_t *out, core_str_t case_id, const settle_pair *pair, core_str_t step);
bool settle_repeat_find(const settle_poll *poll, uint32_t *index);
bool settle_website_masked(core_str_t text, char *room, size_t size, core_str_t *out);

#endif
