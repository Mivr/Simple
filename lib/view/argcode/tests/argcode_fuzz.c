#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"

enum { ARENA_BYTES = 262144, TEXT_BYTES = 4096, RAW_MAX = 4096, TAIL_BYTES = 6 * RAW_MAX + 64, RULES = 16,
       HEADER_BYTES = 2, MODES = 4, PLAIN_BYTES = 64 };

typedef args_rc (*code_reader)(args_reader *reader, const args_field *field, core_str_t *value);

typedef enum value_kind { VALUE_RAW = 0, VALUE_COMPACT, VALUE_CHECKED_IBAN, VALUE_CHECKED_EIK } value_kind;

typedef struct fuzz_rule {
    code_reader read;
    args_field field;
    value_kind kind;
} fuzz_rule;

static const char iban_text[] =
    "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.";
static const char books_iban[] = "iban: give 15 to 34 letters and digits; spaces are removed.";
static const char party_text[] = "lines[0].party_account: give 1 to 34 letters and digits; spaces are removed.";
static const char eik_text[] = "supplier_eik: give 9 or 13 digits.";
static const char vat_text[] =
    "supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.";
static const char bic_text[] = "bic: give 8 or 11 letters and digits starting with four letters.";
static const char label_text[] = "label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.";
static const char currency_text[] =
    "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.";

static const fuzz_rule rules[RULES] = {
    {argcode_iban_checked, {.name = "v", .missing = "v: required.", .wrong = iban_text}, VALUE_CHECKED_IBAN},
    {argcode_iban_shape, {.name = "v", .wrong = iban_text, .low = 1}, VALUE_COMPACT},
    {argcode_iban_shape, {.name = "v", .wrong = iban_text}, VALUE_COMPACT},
    {argcode_compact_account, {.name = "v", .wrong = books_iban, .low = 15, .high = 34}, VALUE_COMPACT},
    {argcode_compact_account, {.name = "v", .wrong = party_text, .low = 1, .high = 34}, VALUE_COMPACT},
    {argcode_md5, {.name = "v", .missing = "v: required.", .wrong = "md5: give 32 hex digits."}, VALUE_RAW},
    {argcode_eik_shape, {.name = "v", .wrong = eik_text, .low = 1}, VALUE_COMPACT},
    {argcode_eik_checked, {.name = "v", .missing = "v: required.", .wrong = "eik: give 9 or 13 digits of a valid EIK."},
     VALUE_CHECKED_EIK},
    {argcode_vat, {.name = "v", .wrong = vat_text, .low = 1}, VALUE_COMPACT},
    {argcode_bic, {.name = "v", .wrong = bic_text}, VALUE_COMPACT},
    {argcode_device_code, {.name = "v", .wrong = "serial: give 1 to 16 letters and digits.", .low = 1}, VALUE_COMPACT},
    {argcode_device_code, {.name = "v", .wrong = "fiscal_memory: give 1 to 16 letters and digits."}, VALUE_COMPACT},
    {argcode_account_label, {.name = "v", .missing = "v: required.", .wrong = label_text}, VALUE_RAW},
    {argcode_device_label, {.name = "v", .wrong = label_text}, VALUE_RAW},
    {argcode_currency, {.name = "v", .wrong = currency_text}, VALUE_RAW},
    {argcode_currency, {.name = "v", .missing = "v: required.", .wrong = currency_text, .bad = "b"}, VALUE_RAW},
};

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];
static char tail_storage[TAIL_BYTES];
static char plain_storage[PLAIN_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool code_byte(char symbol) {
    return (symbol >= 'A' && symbol <= 'Z') || (symbol >= '0' && symbol <= '9');
}

static bool code_bytes(core_str_t value) {
    for (size_t index = 0; index < value.len; index++) {
        if (!code_byte(value.ptr[index])) return false;
    }
    return value.len <= ARGCODE_IBAN_MAX;
}

static bool catalogue_text(const fuzz_rule *rule, const char *text) {
    const args_field *field = &rule->field;
    if (field->missing != NULL && strcmp(text, field->missing) == 0) return true;
    if (field->bad != NULL && strcmp(text, field->bad) == 0) return true;
    return strcmp(text, field->wrong) == 0;
}

static void check_value(const fuzz_rule *rule, core_str_t value) {
    require(value.len == 0 || value.ptr != NULL);
    if (rule->kind != VALUE_RAW) require(code_bytes(value));
    if (rule->kind == VALUE_CHECKED_IBAN) require(argcode_iban_valid(value));
    if (rule->kind == VALUE_CHECKED_EIK) require(argcode_eik_valid(value));
}

static bool compacted(core_str_t given, core_str_t *plain) {
    size_t kept = 0;
    for (size_t index = 0; index < given.len; index++) {
        char symbol = given.ptr[index];
        if (symbol == ' ') continue;
        if (kept == ARGCODE_IBAN_MAX) return false;
        plain_storage[kept++] = symbol >= 'a' && symbol <= 'z' ? (char)(symbol - 'a' + 'A') : symbol;
    }
    *plain = (core_str_t){plain_storage, kept};
    return true;
}

static void check_agreement(const fuzz_rule *rule, const args_reader *reader, args_rc result) {
    core_str_t given = {NULL, 0};
    core_str_t plain = {NULL, 0};
    if (!json_get_str(args_value(reader, "v"), &given)) return;
    if (rule->kind == VALUE_CHECKED_EIK) require((result == ARGS_GIVEN) == argcode_eik_valid(given));
    if (rule->kind != VALUE_CHECKED_IBAN) return;
    require((result == ARGS_GIVEN) == (compacted(given, &plain) && argcode_iban_valid(plain)));
}

static void check_rule(const fuzz_rule *rule, core_str_t tail) {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
    core_str_t value = {NULL, 0};
    args_rc result;
    require(core_arena_init(&arena, arena_storage, sizeof arena_storage));
    require(core_buf_init(&text, text_storage, sizeof text_storage));
    if (!args_open(&reader, &arena, tail, &text)) return;
    result = rule->read(&reader, &rule->field, &value);
    require(result == ARGS_GIVEN || result == ARGS_ABSENT || result == ARGS_FAILED);
    require((result == ARGS_FAILED) == args_failing(&reader));
    if (result == ARGS_FAILED) require(catalogue_text(rule, core_buf_cstr(&text)));
    if (result != ARGS_FAILED) require(core_buf_len(&text) == 0);
    if (result == ARGS_GIVEN) check_value(rule, value);
    check_agreement(rule, &reader, result);
}

static size_t put_escaped(char *out, uint8_t byte) {
    static const char hex[] = "0123456789abcdef";
    if (byte == '"' || byte == '\\') {
        out[0] = '\\';
        out[1] = (char)byte;
        return 2;
    }
    if (byte >= 0x20 && byte != 0x7F) {
        out[0] = (char)byte;
        return 1;
    }
    memcpy(out, "\\u00", 4);
    out[4] = hex[byte >> 4];
    out[5] = hex[byte & 0x0F];
    return 6;
}

static core_str_t member_tail(const uint8_t *raw, size_t size, bool as_string) {
    size_t used = 5;
    memcpy(tail_storage, "{\"v\":", 5);
    if (as_string) tail_storage[used++] = '"';
    for (size_t index = 0; index < size && index < RAW_MAX; index++) {
        if (as_string) used += put_escaped(tail_storage + used, raw[index]);
        else tail_storage[used++] = (char)raw[index];
    }
    if (as_string) tail_storage[used++] = '"';
    tail_storage[used++] = '}';
    return (core_str_t){tail_storage, used};
}

static void check_validity(const uint8_t *raw, size_t size) {
    core_str_t text = {(const char *)raw, size};
    bool iban = argcode_iban_valid(text);
    bool eik = argcode_eik_valid(text);
    if (iban) require(size >= ARGCODE_IBAN_MIN && size <= ARGCODE_IBAN_MAX && code_bytes(text));
    if (eik) require(size == ARGCODE_EIK_SHORT || size == ARGCODE_EIK_LONG);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const fuzz_rule *rule;
    const uint8_t *raw;
    size_t raw_size;
    if (size < HEADER_BYTES) return 0;
    raw = data + HEADER_BYTES;
    raw_size = size - HEADER_BYTES;
    rule = &rules[data[0] % RULES];
    switch (data[1] % MODES) {
    case 0: check_rule(rule, member_tail(raw, raw_size, true)); break;
    case 1: check_rule(rule, member_tail(raw, raw_size, false)); break;
    case 2: check_rule(rule, (core_str_t){(const char *)raw, raw_size}); break;
    default: check_validity(raw, raw_size); break;
    }
    return 0;
}
