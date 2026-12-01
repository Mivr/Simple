#include "systems/club/books/bankbook/bankbook.h"

static core_str_t bankbook_no_text(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

const bankbook_line_t *bankbook_line(const bankbook_slice_t *slice, uint32_t line) {
    (void)slice;
    (void)line;
    return NULL;
}

bool bankbook_line_euro(const bankbook_slice_t *slice, uint32_t line, int64_t *euro) {
    (void)slice;
    (void)line;
    (void)euro;
    return false;
}

uint32_t bankbook_line_by_ref(const bankbook_slice_t *slice, uint8_t account, const uint8_t bank_ref[BANKBOOK_REF_BYTES],
                              bool aggregate) {
    (void)slice;
    (void)account;
    (void)bank_ref;
    (void)aggregate;
    return 0;
}

size_t bankbook_lines_between(const bankbook_slice_t *slice, uint8_t account, int32_t from_day, int32_t to_day,
                              size_t skip, uint32_t *out, size_t cap, size_t *matched) {
    (void)slice;
    (void)account;
    (void)from_day;
    (void)to_day;
    (void)skip;
    (void)out;
    (void)cap;
    (void)matched;
    return 0;
}

core_str_t bankbook_text(const bankbook_slice_t *slice, uint32_t line, uint8_t field) {
    (void)slice;
    (void)line;
    (void)field;
    return bankbook_no_text();
}

core_str_t bankbook_kind_name(uint8_t kind) {
    (void)kind;
    return bankbook_no_text();
}

bool bankbook_kind_from_name(core_str_t name, uint8_t *kind) {
    (void)name;
    (void)kind;
    return false;
}

bool bankbook_ref_from_text(core_str_t text, uint8_t out[BANKBOOK_REF_BYTES]) {
    (void)text;
    (void)out;
    return false;
}

size_t bankbook_ref_to_text(const uint8_t ref[BANKBOOK_REF_BYTES], char *out, size_t cap) {
    (void)ref;
    (void)out;
    (void)cap;
    return 0;
}
