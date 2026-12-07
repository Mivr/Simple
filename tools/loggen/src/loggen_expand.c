#include <string.h>

#include "tools/loggen/src/loggen_format.h"
#include "tools/loggen/src/loggen_words.h"

enum { TAG_BYTES_MAX = 16, PARTY_FIRST = 2, PARTY_SPAN = 5 };

typedef void (*kind_fn)(core_buf_t *out, uint64_t seed, uint64_t value);

typedef struct kind_row {
    const char *name;
    kind_fn put;
} kind_row;

static void put_text(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void kind_date(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_date(out, value);
}

static void kind_month(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_month(out, value);
}

static void kind_iban(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_iban(out, value);
}

static void kind_eik(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_eik(out, value);
}

static void kind_uuid(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_uuid(out, value);
}

static void kind_resv(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_booking_uuid(out, value);
}

static void kind_time(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    loggen_put_time(out, value);
}

static void kind_party(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    core_buf_put_u64(out, PARTY_FIRST + value % PARTY_SPAN);
}

static void kind_word(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    put_text(out, loggen_word(value));
}

static void kind_status(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    put_text(out, loggen_status(value));
}

static void kind_manual(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    put_text(out, loggen_manual_item(value));
}

static void kind_item(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    put_text(out, loggen_computed_item(value));
}

static void kind_currency(core_buf_t *out, uint64_t seed, uint64_t value) {
    (void)seed;
    put_text(out, loggen_currency(value));
}

static const kind_row kinds[] = {
    {"date", kind_date},   {"month", kind_month}, {"iban", kind_iban},   {"eik", kind_eik},     {"uuid", kind_uuid},
    {"resv", kind_resv},   {"time", kind_time},   {"party", kind_party}, {"word", kind_word},   {"status", kind_status},
    {"manual", kind_manual}, {"item", kind_item}, {"currency", kind_currency}, {"name", loggen_put_name},
    {"euro", loggen_put_euro}, {"md5", loggen_put_md5},
};

static bool operand_index(char letter, uint32_t *index) {
    for (uint32_t place = 0; place < 3u; place++) {
        if ("abc"[place] == letter) {
            *index = place;
            return true;
        }
    }
    return false;
}

static size_t find_colon(const char *tag, size_t length) {
    size_t colon = 0;
    while (colon < length && tag[colon] != ':') {
        colon++;
    }
    return colon;
}

static void put_kind(core_buf_t *out, const char *name, size_t length, const loggen_operands *operands) {
    uint32_t index = 0;
    if (!operand_index(name[length + 1u], &index)) {
        return;
    }
    for (size_t row = 0; row < sizeof kinds / sizeof kinds[0]; row++) {
        if (strlen(kinds[row].name) == length && memcmp(kinds[row].name, name, length) == 0) {
            kinds[row].put(out, operands->seed, operands->value[index]);
        }
    }
}

static void put_tag(core_buf_t *out, const char *tag, size_t length, const loggen_operands *operands) {
    uint32_t index = 0;
    size_t colon = find_colon(tag, length);
    if (colon == length && length == 1u && operand_index(tag[0], &index)) {
        core_buf_put_u64(out, operands->value[index]);
    } else if (colon + 2u == length) {
        put_kind(out, tag, colon, operands);
    }
}

void loggen_expand(core_buf_t *out, const char *text, const loggen_operands *operands) {
    size_t place = 0;
    while (text[place] != '\0') {
        size_t close = place;
        if (text[place] != '<') {
            core_buf_put_char(out, text[place]);
            place++;
            continue;
        }
        while (text[close] != '\0' && text[close] != '>') {
            close++;
        }
        put_tag(out, text + place + 1u, close - place - 1u, operands);
        place = text[close] == '\0' ? close : close + 1u;
    }
}
