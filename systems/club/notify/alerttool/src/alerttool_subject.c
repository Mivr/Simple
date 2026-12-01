#include "lib/fmt/eutime/eutime.h"
#include "systems/club/notify/alerttool/src/alerttool_internal.h"

enum {
    NUMBER_AT = 0,
    SINCE_AT = 4,
    NUMBERED_BYTES = 8,
    ID_AT = 0,
    ID_MONTH_AT = 1,
    ID_MONTH_BYTES = 5,
    MONTH_AT = 0,
    MONTH_BYTES = 4,
    CLOSES_AT = 4,
    MONTH_CLOSES_BYTES = 5,
    PERSON_AT = 0,
    WEEK_AT = 4,
    RULE_AT = 8,
    PERSON_WEEK_RULE_BYTES = 9,
    NIGHT_AT = 0,
    NIGHT_BYTES = 4,
    BITS_PER_BYTE = 8,
    BITS_PER_NIBBLE = 4,
    LOW_NIBBLE = 0x0F,
    BYTES_PER_NUMBER = 4
};

typedef bool (*subject_writer_t)(core_buf_t *text, core_str_t words, const uint8_t *subject);

typedef struct {
    uint16_t kind;
    size_t used_bytes;
    subject_writer_t write;
} subject_layout_t;

static const char hex_digits[] = "0123456789abcdef";

static uint32_t subject_number(const uint8_t *subject, size_t offset) {
    uint32_t value = 0;
    size_t byte;
    for (byte = 0; byte < BYTES_PER_NUMBER; byte++) value |= (uint32_t)subject[offset + byte] << (BITS_PER_BYTE * byte);
    return value;
}

static bool zero_from(const uint8_t *subject, size_t first) {
    size_t offset;
    for (offset = first; offset < CLUB_ID_BYTES; offset++) {
        if (subject[offset] != 0) return false;
    }
    return true;
}

static bool day_in_range(int32_t day) {
    return day >= ALERTTOOL_FIRST_DATE_DAY && day <= ALERTTOOL_LAST_DATE_DAY;
}

static void put_words(core_buf_t *text, core_str_t words) {
    alerttool_put_str(text, words);
    core_buf_put_char(text, ' ');
}

static bool month_at(const uint8_t *subject, size_t offset, int32_t *month) {
    *month = (int32_t)subject_number(subject, offset);
    return day_in_range(*month) && eutime_month_first(*month) == *month;
}

static void put_month_text(core_buf_t *text, int32_t month) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_month_to_text(month, shown, sizeof shown);
    core_buf_put(text, shown, written);
}

static bool put_id_month(core_buf_t *text, core_str_t words, const uint8_t *subject) {
    int32_t month;
    if (subject[ID_AT] == 0 || !month_at(subject, ID_MONTH_AT, &month)) return false;
    put_words(text, words);
    alerttool_put_u64(text, subject[ID_AT]);
    alerttool_put(text, ", ");
    put_month_text(text, month);
    return true;
}

static bool put_month(core_buf_t *text, core_str_t words, const uint8_t *subject) {
    int32_t month;
    if (!month_at(subject, MONTH_AT, &month)) return false;
    put_words(text, words);
    put_month_text(text, month);
    return true;
}

static bool put_month_closes(core_buf_t *text, core_str_t words, const uint8_t *subject) {
    if (subject[CLOSES_AT] == 0 || !put_month(text, words, subject)) return false;
    alerttool_put(text, ", close ");
    alerttool_put_u64(text, subject[CLOSES_AT]);
    return true;
}

static bool put_person_week_rule(core_buf_t *text, core_str_t words, const uint8_t *subject) {
    uint32_t person = subject_number(subject, PERSON_AT);
    int32_t week = (int32_t)subject_number(subject, WEEK_AT);
    if (person == 0 || subject[RULE_AT] == 0) return false;
    if (!day_in_range(week) || eutime_week_monday(week) != week) return false;
    put_words(text, words);
    alerttool_put_u64(text, person);
    alerttool_put(text, ", week of ");
    alerttool_put_date(text, week);
    alerttool_put(text, ", rule ");
    alerttool_put_u64(text, subject[RULE_AT]);
    return true;
}

static bool put_night(core_buf_t *text, core_str_t words, const uint8_t *subject) {
    int32_t night = (int32_t)subject_number(subject, NIGHT_AT);
    if (!day_in_range(night)) return false;
    put_words(text, words);
    alerttool_put_date(text, night);
    return true;
}

static const subject_layout_t subject_layouts[] = {
    {NOTIFY_KIND_STATEMENT_MISSING, ID_MONTH_BYTES, put_id_month},
    {NOTIFY_KIND_FISCAL_MISSING, ID_MONTH_BYTES, put_id_month},
    {NOTIFY_KIND_UNMATCHED, MONTH_BYTES, put_month},
    {NOTIFY_KIND_MONTH_OPEN, MONTH_BYTES, put_month},
    {NOTIFY_KIND_CLOSED_CHANGED, MONTH_CLOSES_BYTES, put_month_closes},
    {NOTIFY_KIND_LABOUR_FINDING, PERSON_WEEK_RULE_BYTES, put_person_week_rule},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, MONTH_BYTES, put_month},
    {NOTIFY_KIND_COVERAGE, NIGHT_BYTES, put_night},
};

static const subject_layout_t *layout_of(uint16_t kind) {
    size_t offset;
    for (offset = 0; offset < sizeof subject_layouts / sizeof subject_layouts[0]; offset++) {
        if (subject_layouts[offset].kind == kind) return &subject_layouts[offset];
    }
    return NULL;
}

static void put_hex_subject(core_buf_t *text, const uint8_t *subject) {
    size_t offset;
    alerttool_put(text, "subject ");
    for (offset = 0; offset < CLUB_ID_BYTES; offset++) {
        core_buf_put_char(text, hex_digits[subject[offset] >> BITS_PER_NIBBLE]);
        core_buf_put_char(text, hex_digits[subject[offset] & LOW_NIBBLE]);
    }
}

static bool put_numbered(core_buf_t *text, core_str_t words, const notify_record_t *record) {
    uint32_t number = subject_number(record->subject, NUMBER_AT);
    int32_t since = (int32_t)subject_number(record->subject, SINCE_AT);
    if (number == 0 || !zero_from(record->subject, NUMBERED_BYTES)) return false;
    put_words(text, words);
    if (record->kind == NOTIFY_KIND_CARD_GAP) {
        alerttool_put_date(text, number);
    } else {
        alerttool_put_u64(text, number);
    }
    if (since <= 0) return true;
    alerttool_put(text, ", since night ");
    alerttool_put_date(text, since);
    return true;
}

static bool put_readable(core_buf_t *text, const notify_record_t *record) {
    core_str_t words = notify_subject_words(record->kind);
    const subject_layout_t *layout = layout_of(record->kind);
    if (words.len == 0) return false;
    if (layout == NULL) return put_numbered(text, words, record);
    return zero_from(record->subject, layout->used_bytes) && layout->write(text, words, record->subject);
}

void alerttool_put_subject(core_buf_t *text, const notify_record_t *record) {
    if (!put_readable(text, record)) put_hex_subject(text, record->subject);
}
