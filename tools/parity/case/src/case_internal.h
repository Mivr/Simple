#ifndef TOOLS_PARITY_CASE_SRC_CASE_INTERNAL_H
#define TOOLS_PARITY_CASE_SRC_CASE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/parity/case/case.h"

typedef struct case_reader {
    case_file *file;
    core_buf_t *why;
    core_str_t line;
    size_t cursor;
    int64_t clock;
    uint32_t number;
    bool has_id;
    bool clock_set;
    bool replied;
} case_reader;

typedef struct case_named_text {
    const char *lead;
    core_str_t name;
    const char *tail;
} case_named_text;

bool case_reader_fail(case_reader *reader, const char *text);
bool case_reader_fail_named(case_reader *reader, case_named_text text);
bool case_reader_space(case_reader *reader, const char *missing);
bool case_reader_end(case_reader *reader);
bool case_reader_bare(case_reader *reader, const char *missing, core_str_t *word);
bool case_reader_word(case_reader *reader, const char *missing, case_span *out);
bool case_reader_keep(case_reader *reader, core_str_t bytes, case_span *out);
bool case_reader_step(case_reader *reader, case_kind kind, case_step **out);

bool case_id_valid(core_str_t word);
bool casecmp_repeat_line(core_str_t line);
bool casecmp_repeat_fits(core_str_t new_dump, uint32_t wanted_line, core_str_t wanted);
bool case_name_valid(core_str_t word);
bool case_service_valid(core_str_t word);
bool case_capture_name_valid(core_str_t word);
bool case_path_valid(core_str_t word);
bool case_bare_byte(unsigned char byte);

bool case_read_id(case_reader *reader);
bool case_read_at(case_reader *reader);
bool case_read_call(case_reader *reader);
bool case_read_tools_list(case_reader *reader);
bool case_read_initialize(case_reader *reader);
bool case_read_ticks(case_reader *reader);
bool case_read_answer(case_reader *reader);
bool case_read_crash(case_reader *reader);
bool case_read_capture(case_reader *reader);
bool case_read_credential(case_reader *reader, case_call *call);

size_t case_dollar(core_str_t text, size_t offset, core_str_t *name);
bool case_slot_of(const case_file *file, core_str_t name, uint32_t *slot);

#endif
