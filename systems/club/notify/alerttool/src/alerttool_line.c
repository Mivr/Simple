#include "systems/club/notify/alerttool/src/alerttool_internal.h"

enum { NUMBER_AT = 0, SINCE_AT = 4, TAIL_AT = 8, BITS_PER_BYTE = 8, BYTES_PER_NUMBER = 4 };

static const char hex_digits[] = "0123456789abcdef";
static const alerttool_noun_t open_left_noun = {"open notification left.", "open notifications left."};

static uint32_t subject_number(const uint8_t *subject, size_t at) {
    uint32_t value = 0;
    size_t byte;
    for (byte = 0; byte < BYTES_PER_NUMBER; byte++) value |= (uint32_t)subject[at + byte] << (BITS_PER_BYTE * byte);
    return value;
}

static bool tail_is_zero(const uint8_t *subject) {
    size_t at;
    for (at = TAIL_AT; at < CLUB_ID_BYTES; at++) {
        if (subject[at] != 0) return false;
    }
    return true;
}

static void put_hex_subject(core_buf_t *text, const uint8_t *subject) {
    size_t at;
    alerttool_put(text, "subject ");
    for (at = 0; at < CLUB_ID_BYTES; at++) {
        core_buf_put_char(text, hex_digits[subject[at] >> 4]);
        core_buf_put_char(text, hex_digits[subject[at] & 0x0Fu]);
    }
}

static void put_subject(core_buf_t *text, const notify_record_t *record) {
    uint32_t number = subject_number(record->subject, NUMBER_AT);
    int32_t since = (int32_t)subject_number(record->subject, SINCE_AT);
    core_str_t words = notify_subject_words(record->kind);
    if (number == 0 || words.len == 0 || !tail_is_zero(record->subject)) {
        put_hex_subject(text, record->subject);
        return;
    }
    alerttool_put_str(text, words);
    core_buf_put_char(text, ' ');
    if (record->kind == NOTIFY_KIND_CARD_GAP) {
        alerttool_put_date(text, number);
    } else {
        alerttool_put_u64(text, number);
    }
    if (since <= 0) return;
    alerttool_put(text, ", since night ");
    alerttool_put_date(text, since);
}

static void put_about(core_buf_t *text, const notify_record_t *record) {
    alerttool_put(text, record->state == NOTIFY_STATE_DONE ? " | done | " : " | open | ");
    alerttool_put_str(text, notify_kind_words(record->kind));
    alerttool_put(text, " | for ");
    put_subject(text, record);
    alerttool_put(text, " | night ");
    if (record->night == 0) {
        alerttool_put(text, "-");
    } else {
        alerttool_put_date(text, record->night);
    }
    alerttool_put(text, " | amount ");
    if (record->amount_cents == 0) {
        alerttool_put(text, "-");
    } else {
        alerttool_put_cents(text, record->amount_cents);
    }
}

static void put_done(core_buf_t *text, const alerttool_ctx_t *ctx, const notify_record_t *record,
                     uint32_t notification) {
    if (record->state != NOTIFY_STATE_DONE) return;
    alerttool_put(text, " | done by ");
    alerttool_put_person(text, ctx, record->done_by);
    core_buf_put_char(text, ' ');
    alerttool_put_time(text, record->done_utc);
    if (record->note_len == 0) return;
    if (!notify_note_complete(ctx->notes, notification)) {
        alerttool_put(text, " | note incomplete");
        return;
    }
    alerttool_put(text, " | note: ");
    alerttool_put_str(text, notify_note(ctx->notes, notification));
}

void alerttool_put_notification(core_buf_t *text, const alerttool_ctx_t *ctx, uint32_t notification) {
    const notify_record_t *record = notify_get(ctx->alerts, notification);
    if (record == NULL) return;
    alerttool_put_u64(text, notification);
    put_about(text, record);
    alerttool_put(text, " | ");
    alerttool_put_str(text, notify_title(record));
    alerttool_put(text, " | raised ");
    alerttool_put_time(text, record->raised_utc);
    put_done(text, ctx, record, notification);
    core_buf_put_char(text, '\n');
}

void alerttool_put_open_left(core_buf_t *text, const alerttool_ctx_t *ctx) {
    alerttool_put_count(text, notify_open_count(ctx->alerts), open_left_noun);
    core_buf_put_char(text, '\n');
}
