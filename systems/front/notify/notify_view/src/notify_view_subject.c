#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/notify_view/src/notify_view_glue.h"

enum {
    NOTIFY_VIEW_NUMBER_AT = 0,
    NOTIFY_VIEW_SINCE_AT = 4,
    NOTIFY_VIEW_NUMBERED_BYTES = 8,
    NOTIFY_VIEW_ID_AT = 0,
    NOTIFY_VIEW_ID_MONTH_AT = 1,
    NOTIFY_VIEW_ID_MONTH_BYTES = 5,
    NOTIFY_VIEW_MONTH_AT = 0,
    NOTIFY_VIEW_MONTH_BYTES = 4,
    NOTIFY_VIEW_CLOSES_AT = 4,
    NOTIFY_VIEW_MONTH_CLOSES_BYTES = 5,
    NOTIFY_VIEW_PERSON_AT = 0,
    NOTIFY_VIEW_WEEK_AT = 4,
    NOTIFY_VIEW_RULE_AT = 8,
    NOTIFY_VIEW_PERSON_WEEK_RULE_BYTES = 9,
    NOTIFY_VIEW_NIGHT_AT = 0,
    NOTIFY_VIEW_NIGHT_BYTES = 4,
    NOTIFY_VIEW_BITS_PER_BYTE = 8,
    NOTIFY_VIEW_BITS_PER_NIBBLE = 4,
    NOTIFY_VIEW_LOW_NIBBLE = 0x0F,
    NOTIFY_VIEW_BYTES_PER_NUMBER = 4
};

typedef bool (*notify_view_subject_writer)(rows *builder, core_str_t words, const uint8_t *subject);

typedef struct {
    uint16_t kind;
    size_t used_bytes;
    notify_view_subject_writer write;
} notify_view_layout;

static const char notify_view_hex_digits[] = "0123456789abcdef";

static uint32_t notify_view_number(const uint8_t *subject, size_t offset) {
    uint32_t value = 0;
    for (size_t place = 0; place < NOTIFY_VIEW_BYTES_PER_NUMBER; place++) {
        value |= (uint32_t)subject[offset + place] << (NOTIFY_VIEW_BITS_PER_BYTE * place);
    }
    return value;
}

static bool notify_view_zero_from(const uint8_t *subject, size_t first) {
    for (size_t offset = first; offset < NOTIFY_SUBJECT_BYTES; offset++) {
        if (subject[offset] != 0) return false;
    }
    return true;
}

static bool notify_view_day_at(const uint8_t *subject, size_t offset, int32_t *day) {
    uint32_t value = notify_view_number(subject, offset);
    if (value < NOTIFY_VIEW_FIRST_DATE_DAY || value > NOTIFY_VIEW_LAST_DATE_DAY) return false;
    *day = (int32_t)value;
    return true;
}

static void notify_view_put_words(rows *builder, core_str_t words) {
    rows_text(builder, NOTIFY_VIEW_KEY_SUBJECT, words);
    rows_literal(builder, " ");
}

static bool notify_view_month_at(const uint8_t *subject, size_t offset, int32_t *month) {
    return notify_view_day_at(subject, offset, month) && eutime_month_first(*month) == *month;
}

static void notify_view_put_month_text(rows *builder, int32_t month) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_month_to_text(month, shown, sizeof shown);
    rows_text(builder, NOTIFY_VIEW_KEY_DATE, (core_str_t){shown, written});
}

static bool notify_view_put_id_month(rows *builder, core_str_t words, const uint8_t *subject) {
    int32_t month;
    if (subject[NOTIFY_VIEW_ID_AT] == 0 || !notify_view_month_at(subject, NOTIFY_VIEW_ID_MONTH_AT, &month)) return false;
    notify_view_put_words(builder, words);
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NUMBER, subject[NOTIFY_VIEW_ID_AT]);
    rows_literal(builder, ", ");
    notify_view_put_month_text(builder, month);
    return true;
}

static bool notify_view_put_month(rows *builder, core_str_t words, const uint8_t *subject) {
    int32_t month;
    if (!notify_view_month_at(subject, NOTIFY_VIEW_MONTH_AT, &month)) return false;
    notify_view_put_words(builder, words);
    notify_view_put_month_text(builder, month);
    return true;
}

static bool notify_view_put_month_closes(rows *builder, core_str_t words, const uint8_t *subject) {
    if (subject[NOTIFY_VIEW_CLOSES_AT] == 0 || !notify_view_put_month(builder, words, subject)) return false;
    rows_literal(builder, ", close ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NUMBER, subject[NOTIFY_VIEW_CLOSES_AT]);
    return true;
}

static bool notify_view_put_person_week_rule(rows *builder, core_str_t words, const uint8_t *subject) {
    uint32_t person = notify_view_number(subject, NOTIFY_VIEW_PERSON_AT);
    int32_t week;
    if (person == 0 || subject[NOTIFY_VIEW_RULE_AT] == 0) return false;
    if (!notify_view_day_at(subject, NOTIFY_VIEW_WEEK_AT, &week) || eutime_week_monday(week) != week) return false;
    notify_view_put_words(builder, words);
    rows_unsigned(builder, NOTIFY_VIEW_KEY_PERSON, person);
    rows_literal(builder, ", week of ");
    notify_view_put_date(builder, week);
    rows_literal(builder, ", rule ");
    rows_unsigned(builder, NOTIFY_VIEW_KEY_NUMBER, subject[NOTIFY_VIEW_RULE_AT]);
    return true;
}

static bool notify_view_put_night(rows *builder, core_str_t words, const uint8_t *subject) {
    int32_t night;
    if (!notify_view_day_at(subject, NOTIFY_VIEW_NIGHT_AT, &night)) return false;
    notify_view_put_words(builder, words);
    notify_view_put_date(builder, night);
    return true;
}

static const notify_view_layout notify_view_layouts[] = {
    {NOTIFY_KIND_STATEMENT_MISSING, NOTIFY_VIEW_ID_MONTH_BYTES, notify_view_put_id_month},
    {NOTIFY_KIND_FISCAL_MISSING, NOTIFY_VIEW_ID_MONTH_BYTES, notify_view_put_id_month},
    {NOTIFY_KIND_UNMATCHED, NOTIFY_VIEW_MONTH_BYTES, notify_view_put_month},
    {NOTIFY_KIND_MONTH_OPEN, NOTIFY_VIEW_MONTH_BYTES, notify_view_put_month},
    {NOTIFY_KIND_CLOSED_CHANGED, NOTIFY_VIEW_MONTH_CLOSES_BYTES, notify_view_put_month_closes},
    {NOTIFY_KIND_LABOUR_FINDING, NOTIFY_VIEW_PERSON_WEEK_RULE_BYTES, notify_view_put_person_week_rule},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, NOTIFY_VIEW_MONTH_BYTES, notify_view_put_month},
    {NOTIFY_KIND_COVERAGE, NOTIFY_VIEW_NIGHT_BYTES, notify_view_put_night},
};

static const notify_view_layout *notify_view_layout_of(uint16_t kind) {
    for (size_t place = 0; place < sizeof notify_view_layouts / sizeof notify_view_layouts[0]; place++) {
        if (notify_view_layouts[place].kind == kind) return &notify_view_layouts[place];
    }
    return NULL;
}

static void notify_view_put_hex(rows *builder, const uint8_t *subject) {
    char shown[2 * NOTIFY_SUBJECT_BYTES];
    for (size_t place = 0; place < NOTIFY_SUBJECT_BYTES; place++) {
        shown[2 * place] = notify_view_hex_digits[subject[place] >> NOTIFY_VIEW_BITS_PER_NIBBLE];
        shown[2 * place + 1] = notify_view_hex_digits[subject[place] & NOTIFY_VIEW_LOW_NIBBLE];
    }
    rows_literal(builder, "subject ");
    rows_text(builder, NOTIFY_VIEW_KEY_SUBJECT, (core_str_t){shown, sizeof shown});
}

static bool notify_view_put_numbered(rows *builder, core_str_t words, const alerts_record *record) {
    uint32_t number = notify_view_number(record->subject, NOTIFY_VIEW_NUMBER_AT);
    uint32_t since = notify_view_number(record->subject, NOTIFY_VIEW_SINCE_AT);
    if (number == 0 || !notify_view_zero_from(record->subject, NOTIFY_VIEW_NUMBERED_BYTES)) return false;
    notify_view_put_words(builder, words);
    if (record->kind == NOTIFY_KIND_CARD_GAP) {
        notify_view_put_date(builder, number);
    } else {
        rows_unsigned(builder, NOTIFY_VIEW_KEY_NUMBER, number);
    }
    if (since == 0 || since > INT32_MAX) return true;
    rows_literal(builder, ", since night ");
    notify_view_put_date(builder, since);
    return true;
}

static bool notify_view_put_readable(rows *builder, const alerts_record *record) {
    core_str_t words = alerts_subject_words(record->kind);
    const notify_view_layout *layout = notify_view_layout_of(record->kind);
    if (words.len == 0) return false;
    if (layout == NULL) return notify_view_put_numbered(builder, words, record);
    return notify_view_zero_from(record->subject, layout->used_bytes) && layout->write(builder, words, record->subject);
}

void notify_view_put_subject(rows *builder, const alerts_record *record) {
    if (!notify_view_put_readable(builder, record)) notify_view_put_hex(builder, record->subject);
}
