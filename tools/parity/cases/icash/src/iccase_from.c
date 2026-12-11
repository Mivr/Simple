#include "tools/parity/cases/icash/iccase_from.h"

static const char from_name[] = "OperationCompleteDateFrom=";
static const char listing_name[] = " operations-list.normal ";
static const char taken_less_overlap[] = "2026-01-01%2001%3A28%3A03";

static core_str_t from_of(core_str_t line) {
    size_t start = core_str_find(line, core_str_from_cstr(from_name));
    size_t end;
    if (start == CORE_NPOS) return (core_str_t){NULL, 0};
    start += sizeof from_name - 1u;
    end = start;
    while (end < line.len && line.ptr[end] != '&' && line.ptr[end] != ' ') end++;
    return (core_str_t){line.ptr + start, end - start};
}

static size_t line_end(core_str_t text, size_t start) {
    size_t end = start;
    while (end < text.len && text.ptr[end] != '\n') end++;
    return end;
}

core_str_t iccase_listing_from(core_str_t exchanges, bool last) {
    core_str_t found = {NULL, 0};
    size_t start = 0;
    while (start < exchanges.len) {
        size_t end = line_end(exchanges, start);
        core_str_t line = {exchanges.ptr + start, end - start};
        if (core_str_find(line, core_str_from_cstr(listing_name)) != CORE_NPOS) {
            found = from_of(line);
            if (!last) return found;
        }
        start = end + 1u;
    }
    return found;
}

core_str_t iccase_taken_less_overlap(void) { return core_str_from_cstr(taken_less_overlap); }
