#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/keyset/keyset.h"
#include "lib/fmt/keyset/tests/keyset_fixture.h"

enum { DOC_ROOM = 70000, SEED_ROOM = 8192, EDIT_BYTES = 4, BYTE_BITS = 8 };

typedef enum edit_t { EDIT_OVERWRITE, EDIT_INSERT, EDIT_DELETE, EDIT_TRUNCATE } edit_t;

static char g_seed[KSFX_SEEDS][SEED_ROOM];
static size_t g_seed_len[KSFX_SEEDS];
static keyset_doc_rc_t g_seed_rc[KSFX_SEEDS];
static char g_doc[DOC_ROOM];

void ksfx_fuzz_prepare(void) {
    for (size_t which = 0; which < KSFX_SEEDS; which++) {
        core_str_t text = ksfx_seed(which, &g_seed_rc[which]);
        if (text.ptr == NULL || text.len > SEED_ROOM) {
            abort();
        }
        memcpy(g_seed[which], text.ptr, text.len);
        g_seed_len[which] = text.len;
    }
}

static size_t overwritten(size_t len, size_t index, char byte) {
    if (index < len) {
        g_doc[index] = byte;
    }
    return len;
}

static size_t inserted(size_t len, size_t index, char byte) {
    if (len == DOC_ROOM) {
        return len;
    }
    memmove(g_doc + index + 1, g_doc + index, len - index);
    g_doc[index] = byte;
    return len + 1;
}

static size_t deleted(size_t len, size_t index) {
    if (index < len) {
        memmove(g_doc + index, g_doc + index + 1, len - index - 1);
        return len - 1;
    }
    return len;
}

static size_t apply_edit(size_t len, const uint8_t *edit) {
    size_t index = ((size_t)edit[1] << BYTE_BITS | edit[2]) % (len + 1);
    switch ((edit_t)(edit[0] % EDIT_BYTES)) {
    case EDIT_OVERWRITE:
        return overwritten(len, index, (char)edit[3]);
    case EDIT_INSERT:
        return inserted(len, index, (char)edit[3]);
    case EDIT_DELETE:
        return deleted(len, index);
    case EDIT_TRUNCATE:
        return edit[3] == 0 ? index : len;
    }
    return len;
}

static size_t seed_of(const uint8_t *data) { return (size_t)(data[0] >> 1) % KSFX_SEEDS; }

static core_str_t edited_seed(const uint8_t *data, size_t size) {
    size_t seed = seed_of(data);
    size_t len = g_seed_len[seed];
    memcpy(g_doc, g_seed[seed], len);
    for (size_t index = 1; index + EDIT_BYTES <= size; index += EDIT_BYTES) {
        len = apply_edit(len, data + index);
    }
    return (core_str_t){g_doc, len};
}

core_str_t ksfx_fuzz_document(const uint8_t *data, size_t size) {
    size_t len = size - 1 < DOC_ROOM ? size - 1 : DOC_ROOM;
    if ((data[0] & 1) == 1) {
        return edited_seed(data, size);
    }
    memcpy(g_doc, data + 1, len);
    return (core_str_t){g_doc, len};
}

bool ksfx_fuzz_unedited_seed(const uint8_t *data, size_t size, keyset_doc_rc_t *expected) {
    if ((data[0] & 1) == 0 || size >= 1 + EDIT_BYTES) {
        return false;
    }
    *expected = g_seed_rc[seed_of(data)];
    return true;
}
