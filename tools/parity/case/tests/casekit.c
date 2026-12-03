#include <string.h>

#include "tools/parity/case/tests/casekit.h"

static case_file kit_file;
static char why_memory[CASEKIT_WHY_BYTES];
static char out_memory[CASEKIT_OUT_BYTES];
static char report_memory[CASEKIT_OUT_BYTES];
static char room[CASE_BYTES + 2];
static core_buf_t why_buffer;
static core_buf_t out_buffer;
static core_buf_t report_buffer;
static casecmp_accepted kit_accepted;
static casecmp_counts kit_counts;

case_rc casekit_read_bytes(const char *bytes, uint32_t len) {
    if (!core_buf_init(&why_buffer, why_memory, sizeof why_memory)) {
        return CASE_E_ARG;
    }
    return case_read(&kit_file, (core_str_t){bytes, len}, &why_buffer);
}

case_rc casekit_read(const char *text) {
    return casekit_read_bytes(text, (uint32_t)strlen(text));
}

case_file *casekit_file(void) {
    return &kit_file;
}

const case_step *casekit_step(uint32_t index) {
    return &kit_file.step[index];
}

const char *casekit_why(void) {
    return core_buf_cstr(&why_buffer);
}

bool casekit_text_is(case_span span, const char *expected) {
    return core_str_eq(case_text(&kit_file, span), core_str_from_cstr(expected));
}

char *casekit_room(void) {
    return room;
}

core_buf_t *casekit_out(void) {
    if (!core_buf_init(&out_buffer, out_memory, sizeof out_memory)) {
        return NULL;
    }
    return &out_buffer;
}

const char *casekit_out_text(void) {
    return core_buf_cstr(&out_buffer);
}

case_rc casekit_accept(const char *accepted) {
    if (!core_buf_init(&why_buffer, why_memory, sizeof why_memory)) {
        return CASE_E_ARG;
    }
    return casecmp_read(&kit_accepted, core_str_from_cstr(accepted), &why_buffer);
}

casecmp_verdict casekit_compare(const char *case_id, casekit_sides sides) {
    casecmp_input input = {core_str_from_cstr(case_id),
                           {core_str_from_cstr(sides.old_transcript), core_str_from_cstr(sides.new_transcript)},
                           {core_str_from_cstr(sides.old_dump), core_str_from_cstr(sides.new_dump)}};
    if (!core_buf_init(&report_buffer, report_memory, sizeof report_memory)) {
        return CASECMP_E_ARG;
    }
    return casecmp_run(&input, &kit_accepted, &kit_counts, &report_buffer);
}

const char *casekit_report(void) {
    return core_buf_cstr(&report_buffer);
}

casecmp_counts casekit_counts(void) {
    return kit_counts;
}
