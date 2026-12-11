#include <string.h>

#include "tools/parity/cases/icash/iccase.h"
#include "tools/parity/outside/parity_outside.h"

static const char dump_mark[] = "== dump\n";
static const char exchange_head[] = "exchange ";

static core_str_t line_at(core_str_t text, size_t start) {
    size_t end = start;
    while (end < text.len && text.ptr[end] != '\n') end++;
    return (core_str_t){text.ptr + start, end - start};
}

static core_str_t without_step(core_str_t line) {
    size_t start = 0;
    while (start < line.len && line.ptr[start] != ' ') start++;
    if (start < line.len) start++;
    return (core_str_t){line.ptr + start, line.len - start};
}

void iccase_put_exchanges(core_buf_t *dump, core_str_t exchanges) {
    size_t start = 0;
    while (start < exchanges.len) {
        core_str_t line = line_at(exchanges, start);
        start += line.len + 1u;
        core_buf_put_str(dump, core_str_from_cstr(exchange_head));
        parity_outside_mask(without_step(line), dump);
        core_buf_put_char(dump, '\n');
    }
}

bool iccase_bundle_put(core_buf_t *out, const iccase_block *block) {
    if (out == NULL || block == NULL) return false;
    core_buf_put_str(out, block->transcript);
    core_buf_put_str(out, core_str_from_cstr(dump_mark));
    core_buf_put_str(out, block->dump);
    return !core_buf_overflow(out);
}

bool iccase_bundle_split(core_str_t bundle, iccase_block *block) {
    core_str_t mark = core_str_from_cstr(dump_mark);
    size_t found = core_str_find(bundle, mark);
    if (block == NULL || found == CORE_NPOS || (found > 0 && bundle.ptr[found - 1u] != '\n')) return false;
    block->transcript = (core_str_t){bundle.ptr, found};
    block->dump = (core_str_t){bundle.ptr + found + mark.len, bundle.len - found - mark.len};
    return true;
}
