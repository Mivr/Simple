#include "lib/fmt/cred/tests/credfx.h"

#include <string.h>

core_str_t credfx_view(const char *text) {
    return core_str_from_cstr(text);
}

static bool entry_matches(const credfx_secret *entry, core_str_t name, bool taken, const char *host) {
    return entry->taken == taken && core_str_eq(credfx_view(entry->name), name) && strcmp(entry->host, host) == 0;
}

core_str_t credfx_lookup(const void *context, core_str_t name, bool taken) {
    const credfx_store *store = context;
    core_str_t none = {NULL, 0};
    for (size_t index = 0; index < store->count; index++) {
        if (entry_matches(&store->secrets[index], name, taken, store->host)) {
            return credfx_view(store->secrets[index].value);
        }
    }
    return none;
}

cred_source credfx_source(const credfx_store *store) {
    cred_source source = {.lookup = credfx_lookup, .context = store};
    return source;
}

void credfx_clear(credfx_template *built) {
    memset(built, 0, sizeof *built);
}

void credfx_op(credfx_template *built, uint8_t kind, uint8_t operands, uint16_t bytes) {
    if (CREDFX_TEMPLATE_MAX - built->len < 4) {
        return;
    }
    built->bytes[built->len] = kind;
    built->bytes[built->len + 1] = operands;
    built->bytes[built->len + 2] = (unsigned char)(bytes & 0xFF);
    built->bytes[built->len + 3] = (unsigned char)(bytes >> 8);
    built->len += 4;
}

void credfx_raw(credfx_template *built, uint8_t kind, core_str_t text) {
    credfx_op(built, kind, 0, (uint16_t)text.len);
    if (CREDFX_TEMPLATE_MAX - built->len < text.len) {
        return;
    }
    if (text.len > 0) {
        memcpy(built->bytes + built->len, text.ptr, text.len);
    }
    built->len += text.len;
}

void credfx_text(credfx_template *built, uint8_t kind, const char *text) {
    credfx_raw(built, kind, credfx_view(text));
}

core_str_t credfx_str(const credfx_template *built) {
    core_str_t text = {(const char *)built->bytes, built->len};
    return text;
}

void credfx_prepare(credfx_filled *filled, size_t cap, uint32_t most) {
    memset(filled->storage, 0x5A, sizeof filled->storage);
    (void)core_buf_init(&filled->buf, filled->storage, cap);
    memset(&filled->filled, 0, sizeof filled->filled);
    filled->filled.out = &filled->buf;
    filled->filled.most = most;
}

cred_rc credfx_fill_most(credfx_filled *filled, core_str_t template_bytes, const credfx_store *store, uint32_t most) {
    cred_source source = credfx_source(store);
    credfx_prepare(filled, sizeof filled->storage, most);
    return cred_fill(template_bytes, &source, &filled->filled);
}

cred_rc credfx_fill(credfx_filled *filled, core_str_t template_bytes, const credfx_store *store) {
    return credfx_fill_most(filled, template_bytes, store, CRED_BODY_MAX);
}

bool credfx_in_spans(const credfx_filled *filled, size_t offset) {
    for (uint8_t index = 0; index < filled->filled.spans; index++) {
        size_t start = filled->filled.span_start[index];
        if (offset >= start && offset < start + filled->filled.span_bytes[index]) {
            return true;
        }
    }
    return false;
}

bool credfx_same_layout(const credfx_filled *one, const credfx_filled *two) {
    const cred_filled *first = &one->filled;
    const cred_filled *second = &two->filled;
    return core_buf_len(&one->buf) == core_buf_len(&two->buf) && first->spans == second->spans &&
           memcmp(first->span_start, second->span_start, sizeof first->span_start) == 0 &&
           memcmp(first->span_bytes, second->span_bytes, sizeof first->span_bytes) == 0;
}

bool credfx_spans_cover(const credfx_filled *one, const credfx_filled *two) {
    size_t length = core_buf_len(&one->buf);
    if (!credfx_same_layout(one, two)) {
        return false;
    }
    for (size_t offset = 0; offset < length; offset++) {
        if (one->storage[offset] != two->storage[offset] && !credfx_in_spans(one, offset)) {
            return false;
        }
    }
    return true;
}

bool credfx_spans_inside(const credfx_filled *filled) {
    size_t length = core_buf_len(&filled->buf);
    for (uint8_t index = 0; index < filled->filled.spans; index++) {
        uint64_t end = (uint64_t)filled->filled.span_start[index] + filled->filled.span_bytes[index];
        if (filled->filled.span_bytes[index] == 0 || end > length) {
            return false;
        }
    }
    return filled->filled.spans <= CRED_SEGMENTS;
}

core_str_t credfx_output(const credfx_filled *filled) {
    return core_buf_str(&filled->buf);
}

bool credfx_output_is(const credfx_filled *filled, const char *expected) {
    return core_str_eq(credfx_output(filled), credfx_view(expected));
}

bool credfx_zero_after(const char *storage, size_t from, size_t cap) {
    for (size_t index = from; index < cap; index++) {
        if (storage[index] != 0) {
            return false;
        }
    }
    return true;
}

bool credfx_holds(const char *storage, size_t cap, const char *needle) {
    size_t length = strlen(needle);
    for (size_t index = 0; length > 0 && index + length <= cap; index++) {
        if (memcmp(storage + index, needle, length) == 0) {
            return true;
        }
    }
    return false;
}
