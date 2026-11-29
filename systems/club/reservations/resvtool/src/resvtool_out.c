#include "lib/fmt/eutime/eutime.h"
#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

enum { MINUTE_S = 60, HOUR_S = 3600, DAY_S = 86400, FIRST_PRINTABLE = 0x20, FIELD_WORDS = 7 };

typedef struct {
    uint8_t bit;
    const char *word;
} field_word_t;

static const field_word_t k_field_words[FIELD_WORDS] = {
    {RESV_F_EVENT, "event"}, {RESV_F_TABLE, "table"},   {RESV_F_PARTY, "party"}, {RESV_F_ARRIVAL, "arrival"},
    {RESV_F_NOTES, "notes"}, {RESV_F_STATUS, "status"}, {RESV_F_GUEST, "guest"},
};

bool resvtool_start(void *ctx, core_buf_t *text, bool *is_error, resvtool_run_t *run) {
    resvtool_ctx_t *bound = ctx;
    *run = (resvtool_run_t){bound, NULL, NULL, NULL, NULL, text, is_error};
    *is_error = false;
    run->core = club_slice(&bound->env, RESV_SLICE_CORE);
    run->texts = club_slice(&bound->env, RESV_SLICE_TEXTS);
    run->calendar = club_slice(&bound->env, CLUB_SLICE_CALENDAR);
    run->people = club_slice(&bound->env, CLUB_SLICE_PEOPLE);
    if (run->core != NULL && run->texts != NULL && run->calendar != NULL) return true;
    resvtool_fail(run, "the reservations are not available");
    return false;
}

bool resvtool_finish(const resvtool_run_t *run) {
    return !core_buf_overflow(run->text);
}

void resvtool_fail(const resvtool_run_t *run, const char *line) {
    resvtool_put(run->text, line);
    resvtool_put(run->text, "\n");
    *run->is_error = true;
}

void resvtool_fail_arg(const resvtool_run_t *run, const char *name, const char *rest) {
    resvtool_put(run->text, name);
    resvtool_fail(run, rest);
}

void resvtool_refusal(const resvtool_run_t *run, const char *line) {
    resvtool_put(run->text, "Refused: ");
    resvtool_fail(run, line);
}

void resvtool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void resvtool_put_number(core_buf_t *text, uint64_t number) {
    core_buf_put_u64(text, number);
}

void resvtool_put_value(core_buf_t *text, core_str_t value) {
    size_t at;
    if (value.len == 0) {
        core_buf_put_char(text, '-');
        return;
    }
    for (at = 0; at < value.len; at++) {
        unsigned char byte = (unsigned char)value.ptr[at];
        core_buf_put_char(text, byte < FIRST_PRINTABLE ? ' ' : value.ptr[at]);
    }
}

core_str_t resvtool_padded_str(const char *bytes, size_t cap) {
    size_t len = 0;
    while (len < cap && bytes[len] != '\0') len++;
    return (core_str_t){bytes, len};
}

void resvtool_put_padded(core_buf_t *text, const char *bytes, size_t cap) {
    resvtool_put_value(text, resvtool_padded_str(bytes, cap));
}

void resvtool_put_uuid(core_buf_t *text, const uint8_t id[CLUB_ID_BYTES]) {
    char uuid[RESVTOOL_UUID_TEXT_BYTES];
    size_t written = club_id_to_uuid_text(id, uuid, sizeof uuid);
    core_buf_put(text, uuid, written);
}

void resvtool_put_day(core_buf_t *text, int32_t day) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(day, shown, sizeof shown);
    core_buf_put(text, shown, written);
}

static void put_two_digits(core_buf_t *text, int64_t value) {
    core_buf_put_char(text, (char)('0' + value / 10 % 10));
    core_buf_put_char(text, (char)('0' + value % 10));
}

void resvtool_put_time(core_buf_t *text, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S);
    int64_t second_of_day = ((local % DAY_S) + DAY_S) % DAY_S;
    resvtool_put_day(text, eutime_local_day(utc, CLUB_UTC_OFFSET_S));
    core_buf_put_char(text, ' ');
    put_two_digits(text, second_of_day / HOUR_S);
    core_buf_put_char(text, ':');
    put_two_digits(text, second_of_day % HOUR_S / MINUTE_S);
}

void resvtool_put_arrival(core_buf_t *text, uint16_t minutes) {
    put_two_digits(text, minutes / MINUTE_S);
    core_buf_put_char(text, ':');
    put_two_digits(text, minutes % MINUTE_S);
}

void resvtool_put_fields(core_buf_t *text, uint8_t fields) {
    size_t at;
    bool first = true;
    if (fields == 0) {
        core_buf_put_char(text, '-');
        return;
    }
    for (at = 0; at < FIELD_WORDS; at++) {
        if ((fields & k_field_words[at].bit) == 0) continue;
        if (!first) resvtool_put(text, ", ");
        resvtool_put(text, k_field_words[at].word);
        first = false;
    }
}

void resvtool_put_count(core_buf_t *text, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(text, count);
    core_buf_put_char(text, ' ');
    resvtool_put(text, count == 1 ? one : many);
}

void resvtool_put_person(const resvtool_run_t *run, uint32_t person) {
    core_str_t name = people_name(run->people, person);
    if (name.len > 0) {
        resvtool_put_value(run->text, name);
        return;
    }
    resvtool_put(run->text, "person ");
    core_buf_put_u64(run->text, person);
}

const char *resvtool_status_word(uint8_t status) {
    if (status == RESV_ACTIVE) return "active";
    if (status == RESV_CANCELLED) return "cancelled";
    return "not booked";
}

const char *resvtool_mark_word(uint8_t mark) {
    if (mark == RESV_MARK_WAITING) return "change waiting";
    if (mark == RESV_MARK_FAILED) return "last change failed";
    return "in sync";
}
