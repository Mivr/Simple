#include <string.h>

#include "tools/parity/cases/notifications/ntcase_bundle.h"

typedef struct line_set {
    core_str_t line[NTCASE_DELTA_LINES];
    size_t count;
} line_set;

static line_set base_lines;
static line_set dump_lines;

static bool split(core_str_t text, line_set *set) {
    core_str_t rest = text;
    set->count = 0;
    while (rest.len > 0) {
        size_t newline = core_str_find(rest, core_str_from_cstr("\n"));
        size_t length = newline == CORE_NPOS ? rest.len : newline + 1u;
        if (set->count == NTCASE_DELTA_LINES) {
            return false;
        }
        set->line[set->count++] = (core_str_t){rest.ptr, length};
        rest = (core_str_t){rest.ptr + length, rest.len - length};
    }
    return true;
}

static void put_number(core_buf_t *out, char mark, size_t value) {
    core_buf_put_char(out, mark);
    core_buf_put_u64(out, value);
    core_buf_put_char(out, '\n');
}

static void put_added(core_buf_t *out, core_str_t line) {
    core_buf_put_char(out, '+');
    core_buf_put_str(out, line);
}

static size_t run_length(size_t from_base, size_t from_dump) {
    size_t run = 0;
    while (from_base + run < base_lines.count && from_dump + run < dump_lines.count &&
           core_str_eq(base_lines.line[from_base + run], dump_lines.line[from_dump + run])) {
        run++;
    }
    return run;
}

static size_t find_base(size_t from_base, size_t from_dump) {
    for (size_t step = 1; step <= NTCASE_DELTA_WINDOW && from_base + step < base_lines.count; step++) {
        if (core_str_eq(base_lines.line[from_base + step], dump_lines.line[from_dump])) {
            return step;
        }
    }
    return 0;
}

static size_t find_dump(size_t from_base, size_t from_dump) {
    for (size_t step = 1; step <= NTCASE_DELTA_WINDOW && from_dump + step < dump_lines.count; step++) {
        if (core_str_eq(dump_lines.line[from_dump + step], base_lines.line[from_base])) {
            return step;
        }
    }
    return 0;
}

static void change(core_buf_t *out, size_t *from_base, size_t *from_dump) {
    size_t skip = find_base(*from_base, *from_dump);
    size_t add = find_dump(*from_base, *from_dump);
    if (skip == 0 && add == 0) {
        put_number(out, '-', 1);
        put_added(out, dump_lines.line[*from_dump]);
        (*from_base)++;
        (*from_dump)++;
    } else if (add == 0 || (skip != 0 && skip <= add)) {
        put_number(out, '-', skip);
        *from_base += skip;
    } else {
        for (size_t index = 0; index < add; index++) {
            put_added(out, dump_lines.line[*from_dump + index]);
        }
        *from_dump += add;
    }
}

static bool ends_whole(core_str_t text) {
    return text.len == 0 || text.ptr[text.len - 1u] == '\n';
}

static void step_forward(core_buf_t *out, size_t *from_base, size_t *from_dump) {
    size_t run = run_length(*from_base, *from_dump);
    if (run > 0) {
        put_number(out, '=', run);
        *from_base += run;
        *from_dump += run;
    } else if (*from_base >= base_lines.count) {
        put_added(out, dump_lines.line[(*from_dump)++]);
    } else if (*from_dump >= dump_lines.count) {
        put_number(out, '-', base_lines.count - *from_base);
        *from_base = base_lines.count;
    } else {
        change(out, from_base, from_dump);
    }
}

bool ntcase_delta_make(core_str_t base, core_str_t dump, core_buf_t *out) {
    size_t from_base = 0;
    size_t from_dump = 0;
    if (!ends_whole(base) || !ends_whole(dump) || !split(base, &base_lines) || !split(dump, &dump_lines)) {
        return false;
    }
    while (from_base < base_lines.count || from_dump < dump_lines.count) {
        step_forward(out, &from_base, &from_dump);
    }
    return !core_buf_overflow(out);
}
