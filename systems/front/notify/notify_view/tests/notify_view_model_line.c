#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/front/notify/notify_view/tests/notify_view_model.h"

enum { MODEL_FIRST_DAY = 10957, MODEL_LAST_DATE = 47481, MODEL_SUBJECT = 16 };

typedef struct model_kind {
    uint16_t kind;
    const char *words;
    const char *subject_words;
} model_kind;

static const model_kind kinds[] = {
    {NOTIFY_KIND_PAYMENT_OVERDUE, "payment overdue", "payment request"},
    {NOTIFY_KIND_CARD_GAP, "card income gap", "night"},
    {NOTIFY_KIND_ADAPTER_FAILING, "adapter failing", "adapter"},
    {NOTIFY_KIND_INVOICE_UNPAID, "invoice unpaid", "invoice"},
    {NOTIFY_KIND_STATEMENT_MISSING, "statement missing", "account"},
    {NOTIFY_KIND_FISCAL_MISSING, "fiscal reports missing", "device"},
    {NOTIFY_KIND_UNMATCHED, "unmatched money", "month"},
    {NOTIFY_KIND_MONTH_OPEN, "month not closed", "month"},
    {NOTIFY_KIND_CLOSED_CHANGED, "closed month changed", "month"},
    {NOTIFY_KIND_LABOUR_FINDING, "labour rule broken", "person"},
    {NOTIFY_KIND_SCHEDULE_UNAPPROVED, "schedule not approved", "month"},
    {NOTIFY_KIND_COVERAGE, "staffing rule failed", "night"},
};

static const model_kind *kind_of(uint16_t kind) {
    for (size_t place = 0; place < sizeof kinds / sizeof kinds[0]; place++) {
        if (kinds[place].kind == kind) return &kinds[place];
    }
    return NULL;
}

static uint32_t word_at(const uint8_t *subject, size_t offset) {
    return (uint32_t)subject[offset] | (uint32_t)subject[offset + 1u] << 8 | (uint32_t)subject[offset + 2u] << 16 |
           (uint32_t)subject[offset + 3u] << 24;
}

static bool zero_after(const uint8_t *subject, size_t used) {
    for (size_t place = used; place < MODEL_SUBJECT; place++) {
        if (subject[place] != 0) return false;
    }
    return true;
}

static bool in_century(uint32_t day) {
    return day >= MODEL_FIRST_DAY && day <= MODEL_LAST_DATE;
}

static bool month_start(uint32_t day) {
    return in_century(day) && eutime_month_first((int32_t)day) == (int32_t)day;
}

static void put_month(model_text *out, uint32_t day) {
    char text[16];
    notify_view_model_put(out, text, eutime_month_to_text((int32_t)day, text, sizeof text));
}

static void put_hex(model_text *out, const uint8_t *subject) {
    static const char digits[] = "0123456789abcdef";
    notify_view_model_put_text(out, "subject ");
    for (size_t place = 0; place < MODEL_SUBJECT; place++) {
        notify_view_model_put(out, &digits[subject[place] >> 4], 1);
        notify_view_model_put(out, &digits[subject[place] & 15u], 1);
    }
}

static bool put_account(model_text *out, const model_kind *row, const uint8_t *subject) {
    if (subject[0] == 0 || !month_start(word_at(subject, 1)) || !zero_after(subject, 5)) return false;
    notify_view_model_put_text(out, row->subject_words);
    notify_view_model_put_text(out, " ");
    notify_view_model_put_number(out, subject[0]);
    notify_view_model_put_text(out, ", ");
    put_month(out, word_at(subject, 1));
    return true;
}

static bool put_month_kind(model_text *out, const model_kind *row, const uint8_t *subject, bool closes) {
    size_t used = closes ? 5u : 4u;
    if (!month_start(word_at(subject, 0)) || !zero_after(subject, used)) return false;
    if (closes && subject[4] == 0) return false;
    notify_view_model_put_text(out, row->subject_words);
    notify_view_model_put_text(out, " ");
    put_month(out, word_at(subject, 0));
    if (!closes) return true;
    notify_view_model_put_text(out, ", close ");
    notify_view_model_put_number(out, subject[4]);
    return true;
}

static bool put_labour(model_text *out, const model_kind *row, const uint8_t *subject) {
    uint32_t week = word_at(subject, 4);
    if (word_at(subject, 0) == 0 || subject[8] == 0 || !zero_after(subject, 9)) return false;
    if (!in_century(week) || eutime_week_monday((int32_t)week) != (int32_t)week) return false;
    notify_view_model_put_text(out, row->subject_words);
    notify_view_model_put_text(out, " ");
    notify_view_model_put_number(out, word_at(subject, 0));
    notify_view_model_put_text(out, ", week of ");
    notify_view_model_put_date(out, week);
    notify_view_model_put_text(out, ", rule ");
    notify_view_model_put_number(out, subject[8]);
    return true;
}

static bool put_night(model_text *out, const model_kind *row, const uint8_t *subject) {
    if (!in_century(word_at(subject, 0)) || !zero_after(subject, 4)) return false;
    notify_view_model_put_text(out, row->subject_words);
    notify_view_model_put_text(out, " ");
    notify_view_model_put_date(out, word_at(subject, 0));
    return true;
}

static bool put_numbered(model_text *out, const model_kind *row, const alerts_record *record) {
    uint32_t number = word_at(record->subject, 0);
    uint32_t since = word_at(record->subject, 4);
    if (number == 0 || !zero_after(record->subject, 8)) return false;
    notify_view_model_put_text(out, row->subject_words);
    notify_view_model_put_text(out, " ");
    if (record->kind == NOTIFY_KIND_CARD_GAP) notify_view_model_put_date(out, number);
    else notify_view_model_put_number(out, number);
    if (since == 0 || since > INT32_MAX) return true;
    notify_view_model_put_text(out, ", since night ");
    notify_view_model_put_date(out, since);
    return true;
}

static bool put_readable(model_text *out, const alerts_record *record) {
    const model_kind *row = kind_of(record->kind);
    const uint8_t *subject = record->subject;
    if (row == NULL) return false;
    switch (record->kind) {
        case NOTIFY_KIND_STATEMENT_MISSING:
        case NOTIFY_KIND_FISCAL_MISSING: return put_account(out, row, subject);
        case NOTIFY_KIND_UNMATCHED:
        case NOTIFY_KIND_MONTH_OPEN:
        case NOTIFY_KIND_SCHEDULE_UNAPPROVED: return put_month_kind(out, row, subject, false);
        case NOTIFY_KIND_CLOSED_CHANGED: return put_month_kind(out, row, subject, true);
        case NOTIFY_KIND_LABOUR_FINDING: return put_labour(out, row, subject);
        case NOTIFY_KIND_COVERAGE: return put_night(out, row, subject);
        default: return put_numbered(out, row, record);
    }
}

void model_put_subject(model_text *out, const alerts_record *record) {
    static model_text attempt;
    attempt.length = 0;
    attempt.overflow = false;
    if (put_readable(&attempt, record) && !attempt.overflow) {
        notify_view_model_put(out, attempt.bytes, attempt.length);
        return;
    }
    put_hex(out, record->subject);
}

const alerts_record *notify_view_model_record(const model_case *current, uint32_t notification) {
    if (notification == 0 || notification > current->list->n_records || notification > NOTIFY_CAP) return NULL;
    return &current->list->records[notification - 1u];
}

static void put_about(model_text *out, const alerts_record *record) {
    const model_kind *row = kind_of(record->kind);
    notify_view_model_put_text(out, record->state == ALERTS_STATE_DONE ? " | done | " : " | open | ");
    if (row != NULL) notify_view_model_put_text(out, row->words);
    notify_view_model_put_text(out, " | for ");
    model_put_subject(out, record);
    notify_view_model_put_text(out, " | night ");
    if (record->night == 0) notify_view_model_put_text(out, "-");
    else notify_view_model_put_date(out, record->night);
    notify_view_model_put_text(out, " | amount ");
    if (record->amount_cents == 0) notify_view_model_put_text(out, "-");
    else notify_view_model_put_cents(out, record->amount_cents);
}

static void put_done(const model_case *current, model_text *out, const alerts_record *record) {
    const alerts_list *list = current->list;
    if (record->state != ALERTS_STATE_DONE) return;
    notify_view_model_put_text(out, " | done by ");
    notify_view_model_put_person(current, out, record->done_by);
    notify_view_model_put_text(out, " ");
    notify_view_model_put_time(out, record->done_utc);
    if (record->note_bytes == 0) return;
    if (record->note_at > ALERTS_NOTE_POOL || record->note_bytes > ALERTS_NOTE_POOL - record->note_at) {
        notify_view_model_put_text(out, " | note incomplete");
        return;
    }
    notify_view_model_put_text(out, " | note: ");
    notify_view_model_put(out, list->pool + record->note_at, record->note_bytes);
}

void notify_view_model_put_line(const model_case *current, model_text *out, uint32_t notification) {
    const alerts_record *record = notify_view_model_record(current, notification);
    if (record == NULL) return;
    notify_view_model_put_number(out, notification);
    put_about(out, record);
    notify_view_model_put_text(out, " | ");
    if (record->title_bytes <= NOTIFY_TITLE_MAX) notify_view_model_put(out, record->title, record->title_bytes);
    notify_view_model_put_text(out, " | raised ");
    notify_view_model_put_time(out, record->raised_utc);
    put_done(current, out, record);
    notify_view_model_put_text(out, "\n");
}

void model_put_open_left(const model_case *current, model_text *out) {
    notify_view_model_put_counted(out, current->list->n_open, "open notification left.", "open notifications left.");
    notify_view_model_put_text(out, "\n");
}
