#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/argday/argday.h"

enum { ARENA_BYTES = 65536, TEXT_BYTES = 1024, TAIL_BYTES = 4096, VALUE_MAX = 600, CANON_BYTES = 16, HEADER_BYTES = 1 };
enum { SPELL_ESCAPED = 0, SPELL_RAW_HIGH = 1, SPELL_DATE_BYTES = 2, SHAPE_KEEP_BELOW = 245, TODAY_STEP = 150 };

static _Alignas(64) unsigned char arena_storage[ARENA_BYTES];
static char text_storage[TEXT_BYTES];
static char tail_storage[TAIL_BYTES];
static core_arena_t fuzz_arena;
static core_buf_t fuzz_text;

static const char hex_digits[] = "0123456789abcdef";
static const char date_bytes[] = "0123456789012-:/ ";
static const args_field day_field = {.name = "v", .missing = "m", .wrong = "w", .bad = "b"};
static const args_field plain_field = {.name = "v", .wrong = "w"};

typedef args_rc (*day_reader)(args_reader *reader, const args_field *field, int32_t *value);
typedef args_rc (*minute_reader)(args_reader *reader, const args_field *field, uint16_t *value);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool open_reader(args_reader *reader, core_str_t tail, int32_t today) {
    require(core_arena_init(&fuzz_arena, arena_storage, sizeof arena_storage));
    require(core_buf_init(&fuzz_text, text_storage, sizeof text_storage));
    if (!args_open(reader, &fuzz_arena, tail, &fuzz_text)) return false;
    reader->today = today;
    return true;
}

static core_str_t member_string(const args_reader *reader) {
    core_str_t read = {NULL, 0};
    if (!json_get_str(args_value(reader, "v"), &read)) return (core_str_t){NULL, 0};
    return read;
}

static void check_failure(const args_reader *reader, args_rc result, const args_field *field) {
    core_str_t written = core_buf_str(reader->text);
    require((result == ARGS_FAILED) == args_failing(reader));
    if (result != ARGS_FAILED) require(written.len == 0);
    if (result == ARGS_ABSENT) require(args_value(reader, "v") == NULL && field->missing == NULL);
    if (result == ARGS_FAILED) require(written.len == 1 && strchr("mwb", written.ptr[0]) != NULL);
}

static void check_canonical(core_str_t given, const char *canon, size_t canon_len) {
    require(canon_len > 0 && given.len == canon_len && memcmp(given.ptr, canon, canon_len) == 0);
}

typedef struct day_case {
    day_reader read;
    int32_t first;
    int32_t last;
    bool month;
} day_case;

static const day_case day_cases[] = {
    {argday_day_1970, ARGDAY_DAY_1970_FIRST, ARGDAY_DAY_1970_LAST, false},
    {argday_day_2000, ARGDAY_DAY_2000_FIRST, ARGDAY_DAY_2000_LAST, false},
    {argday_month, ARGDAY_DAY_2000_FIRST, ARGDAY_DAY_2000_LAST, true},
    {argday_month_started, ARGDAY_DAY_2000_FIRST, ARGDAY_DAY_2000_LAST, true},
};

static void check_day(core_str_t tail, const day_case *checked, int32_t today) {
    args_reader reader;
    int32_t value = -1;
    char canon[CANON_BYTES];
    const args_field *field = (today & 1) != 0 ? &day_field : &plain_field;
    args_rc result;
    if (!open_reader(&reader, tail, today)) return;
    result = checked->read(&reader, field, &value);
    check_failure(&reader, result, field);
    if (result != ARGS_GIVEN) {
        require(value == -1);
        return;
    }
    require(value >= checked->first && value <= checked->last);
    if (checked->read == argday_month_started) require(value <= eutime_month_first(today));
    if (checked->month) check_canonical(member_string(&reader), canon, eutime_month_to_text(value, canon, sizeof canon));
    if (!checked->month) check_canonical(member_string(&reader), canon, eutime_day_to_text(value, canon, sizeof canon));
}

static void check_minutes(core_str_t tail, minute_reader read, uint16_t last) {
    args_reader reader;
    uint16_t value = UINT16_MAX;
    char canon[CANON_BYTES];
    args_rc result;
    if (!open_reader(&reader, tail, 0)) return;
    result = read(&reader, &day_field, &value);
    check_failure(&reader, result, &day_field);
    if (result != ARGS_GIVEN) {
        require(value == UINT16_MAX);
        return;
    }
    require(value <= last);
    canon[0] = (char)('0' + value / 600);
    canon[1] = (char)('0' + value / 60 % 10);
    canon[2] = ':';
    canon[3] = (char)('0' + value % 60 / 10);
    canon[4] = (char)('0' + value % 10);
    check_canonical(member_string(&reader), canon, 5);
}

static int32_t today_of(const uint8_t *data, size_t size) {
    uint32_t today = 0;
    for (size_t index = 0; index < size && index < 4; index++) today = today << 8 | data[index];
    return (int32_t)today;
}

static int32_t today_near(const uint8_t *bytes, size_t size) {
    if (size == 0) return 0;
    return (int32_t)(ARGDAY_DAY_2000_FIRST - TODAY_STEP * 2 + bytes[size - 1] * TODAY_STEP);
}

static void check_all(core_str_t tail, int32_t today) {
    for (size_t index = 0; index < sizeof day_cases / sizeof day_cases[0]; index++) {
        check_day(tail, &day_cases[index], today);
    }
    check_minutes(tail, argday_clock_hm, ARGDAY_CLOCK_HM_LAST);
    check_minutes(tail, argday_arrival, ARGDAY_ARRIVAL_LAST);
}

static void put_escaped(size_t *length, unsigned char byte) {
    if (byte >= 0x20 && byte < 0x7F && byte != '"' && byte != '\\') {
        tail_storage[(*length)++] = (char)byte;
        return;
    }
    memcpy(tail_storage + *length, "\\u00", 4);
    tail_storage[*length + 4] = hex_digits[byte >> 4];
    tail_storage[*length + 5] = hex_digits[byte & 0x0F];
    *length += 6;
}

static unsigned char spelled(uint8_t byte, uint8_t form) {
    if (form == SPELL_DATE_BYTES) return (unsigned char)date_bytes[byte % (sizeof date_bytes - 1)];
    return byte;
}

static core_str_t value_tail(const uint8_t *bytes, size_t size, uint8_t form) {
    size_t length = 6;
    size_t count = size < VALUE_MAX ? size : VALUE_MAX;
    memcpy(tail_storage, "{\"v\":\"", 6);
    for (size_t index = 0; index < count; index++) {
        unsigned char byte = spelled(bytes[index], form);
        if (form == SPELL_RAW_HIGH && byte >= 0x80) tail_storage[length++] = (char)byte;
        if (form != SPELL_RAW_HIGH || byte < 0x80) put_escaped(&length, byte);
    }
    memcpy(tail_storage + length, "\"}", 2);
    return (core_str_t){tail_storage, length + 2};
}

static unsigned char shaped(char form, uint8_t byte) {
    if (byte >= SHAPE_KEEP_BELOW) return byte;
    return form == 'd' ? (unsigned char)('0' + byte % 10) : (unsigned char)form;
}

static core_str_t shaped_tail(const uint8_t *bytes, size_t size) {
    static const char *const forms[] = {"20dd-dd-dd", "20dd-dd", "dd:dd", "dddd-dd-dd", "dddd-dd", "1d:dd", "2d:dd"};
    const char *form = forms[size > 0 ? bytes[0] % (sizeof forms / sizeof forms[0]) : 0];
    size_t form_len = strlen(form);
    size_t length = 6;
    memcpy(tail_storage, "{\"v\":\"", 6);
    for (size_t index = 0; index < form_len && index + 1 < size; index++) {
        put_escaped(&length, shaped(form[index], bytes[index + 1]));
    }
    memcpy(tail_storage + length, "\"}", 2);
    return (core_str_t){tail_storage, length + 2};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const uint8_t *rest = NULL;
    size_t rest_size = 0;
    if (size < HEADER_BYTES) return 0;
    rest = data + HEADER_BYTES;
    rest_size = size - HEADER_BYTES;
    switch (data[0] % 5) {
    case 0: check_all((core_str_t){(const char *)rest, rest_size}, today_of(rest, rest_size)); break;
    case 1: check_all(value_tail(rest, rest_size, SPELL_ESCAPED), today_of(rest, rest_size)); break;
    case 2: check_all(value_tail(rest, rest_size, SPELL_RAW_HIGH), today_of(rest, rest_size)); break;
    case 3: check_all(value_tail(rest, rest_size, SPELL_DATE_BYTES), (int32_t)(ARGDAY_DAY_2000_FIRST + data[0] * TODAY_STEP)); break;
    default: check_all(shaped_tail(rest, rest_size), today_near(rest, rest_size)); break;
    }
    return 0;
}
