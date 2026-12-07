#include <string.h>

#include "tools/parity/cases/notifications/ntcase_bundle.h"

enum { HEADER_BYTES = 256 };

static void put_header(core_buf_t *out, core_str_t case_id, const char *kind) {
    core_buf_put_str(out, core_str_from_cstr("== "));
    core_buf_put_str(out, case_id);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(kind));
    core_buf_put_char(out, '\n');
}

bool ntcase_bundle_put(core_buf_t *out, core_str_t case_id, const ntcase_block *block, core_str_t base) {
    put_header(out, case_id, "transcript");
    core_buf_put_str(out, block->transcript);
    put_header(out, case_id, "dump");
    return ntcase_delta_make(base, block->dump, out) && !core_buf_overflow(out);
}

static bool after_header(core_str_t bundle, core_str_t case_id, const char *kind, core_str_t *rest) {
    char room[HEADER_BYTES];
    core_buf_t header;
    size_t found;
    size_t skip;
    if (!core_buf_init(&header, room, sizeof room)) {
        return false;
    }
    put_header(&header, case_id, kind);
    found = core_str_find(bundle, core_buf_str(&header));
    if (core_buf_overflow(&header) || found == CORE_NPOS) {
        return false;
    }
    skip = found + core_buf_len(&header);
    *rest = (core_str_t){bundle.ptr + skip, bundle.len - skip};
    return true;
}

static size_t section_length(core_str_t rest) {
    size_t next;
    if (core_str_starts_with(rest, core_str_from_cstr("== "))) {
        return 0;
    }
    next = core_str_find(rest, core_str_from_cstr("\n== "));
    return next == CORE_NPOS ? rest.len : next + 1;
}

static bool section_of(core_str_t bundle, core_str_t case_id, const char *kind, core_str_t *section) {
    core_str_t rest;
    if (!after_header(bundle, case_id, kind, &rest)) {
        return false;
    }
    *section = (core_str_t){rest.ptr, section_length(rest)};
    return true;
}

bool ntcase_bundle_find(const ntcase_lookup *lookup, core_str_t case_id, ntcase_block *block) {
    core_str_t delta;
    if (!section_of(lookup->bundle, case_id, "transcript", &block->transcript) || !section_of(lookup->bundle, case_id, "dump", &delta)) {
        return false;
    }
    if (!ntcase_delta_apply(lookup->base, delta, lookup->room)) {
        return false;
    }
    block->dump = core_buf_str(lookup->room);
    return true;
}

bool ntcase_bundle_transcript(core_str_t bundle, core_str_t case_id, core_str_t *transcript) {
    return section_of(bundle, case_id, "transcript", transcript);
}

core_str_t ntcase_line_of(core_str_t text, size_t number) {
    core_str_t rest = text;
    for (size_t index = 1; rest.len > 0; index++) {
        size_t newline = core_str_find(rest, core_str_from_cstr("\n"));
        size_t length = newline == CORE_NPOS ? rest.len : newline;
        if (index == number) {
            return (core_str_t){rest.ptr, length};
        }
        rest = (core_str_t){rest.ptr + length + (newline == CORE_NPOS ? 0u : 1u), rest.len - length - (newline == CORE_NPOS ? 0u : 1u)};
    }
    return (core_str_t){text.ptr + text.len, 0};
}

size_t ntcase_line_difference(core_str_t left, core_str_t right) {
    size_t common = 0;
    size_t number = 1;
    size_t limit = left.len < right.len ? left.len : right.len;
    if (left.len == right.len && memcmp(left.ptr, right.ptr, left.len) == 0) {
        return 0;
    }
    while (common < limit && left.ptr[common] == right.ptr[common]) {
        common++;
    }
    for (size_t index = 0; index < common; index++) {
        number += left.ptr[index] == '\n' ? 1u : 0u;
    }
    return number;
}
