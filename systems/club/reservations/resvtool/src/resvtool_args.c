#include "lib/fmt/eutime/eutime.h"
#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

enum { FIRST_PRINTABLE = 0x20, CONTINUATION_MASK = 0xC0, CONTINUATION_BYTE = 0x80, MINUTES_PER_HOUR = 60 };

static const char k_reservation_example[] = "2b7e1516-28ae-4d2a-9f15-88094f3c4a01";

const resvtool_text_rule_t resvtool_table_rule = {"table", 1, RESV_TABLE_BYTES};
const resvtool_text_rule_t resvtool_notes_rule = {"notes", 0, RESV_NOTES_MAX};
const resvtool_text_rule_t resvtool_reason_rule = {"reason", 1, RESV_CANCEL_REASON_MAX};
const resvtool_text_rule_t resvtool_name_rule = {"guest_name", 1, RESV_NAME_MAX};
const resvtool_text_rule_t resvtool_phone_rule = {"phone", 0, RESV_PHONE_MAX};
const resvtool_text_rule_t resvtool_email_rule = {"email", 0, RESV_EMAIL_MAX};

static const json_value_t *member(const json_value_t *args, const char *name) {
    return json_obj_get(args, core_str_from_cstr(name));
}

bool resvtool_given(const json_value_t *args, const char *name) {
    return member(args, name) != NULL;
}

static bool known(const char *const *names, size_t n, core_str_t key) {
    size_t at;
    for (at = 0; at < n; at++) {
        if (core_str_eq(key, core_str_from_cstr(names[at]))) return true;
    }
    return false;
}

static void put_key(core_buf_t *text, core_str_t key) {
    size_t len = key.len < RESVTOOL_KEY_SHOWN ? key.len : RESVTOOL_KEY_SHOWN;
    while (len > 0 && len < key.len && ((unsigned char)key.ptr[len] & CONTINUATION_MASK) == CONTINUATION_BYTE) len--;
    resvtool_put_value(text, (core_str_t){key.ptr, len});
    if (len < key.len) resvtool_put(text, "...");
}

bool resvtool_args_known(const resvtool_run_t *run, const json_value_t *args, const char *const *names, size_t n) {
    size_t at;
    if (args != NULL && json_type(args) != JSON_OBJECT) {
        resvtool_fail(run, "arguments must be an object");
        return false;
    }
    for (at = 0; at < json_len(args); at++) {
        core_str_t key = json_key_at(args, at);
        if (known(names, n, key)) continue;
        resvtool_put(run->text, "unknown argument ");
        put_key(run->text, key);
        resvtool_fail(run, "");
        return false;
    }
    return true;
}

bool resvtool_arg_uuid(const resvtool_run_t *run, const json_value_t *args, const char *name, const char *example,
                       uint8_t id[CLUB_ID_BYTES]) {
    core_str_t text;
    if (json_get_str(member(args, name), &text) && club_id_from_uuid_text(id, text.ptr, text.len)) return true;
    resvtool_put(run->text, name);
    resvtool_put(run->text, ": expected a UUID such as ");
    resvtool_fail(run, example);
    return false;
}

bool resvtool_arg_reservation(const resvtool_run_t *run, const json_value_t *args, uint8_t id[CLUB_ID_BYTES]) {
    resv_view_t view;
    if (!resvtool_arg_uuid(run, args, "reservation_id", k_reservation_example, id)) return false;
    if (resv_view(run->core, id, &view)) return true;
    resvtool_fail(run, "reservation_id: no reservation with this id");
    return false;
}

bool resvtool_arg_date(const resvtool_run_t *run, const json_value_t *args, int32_t *day) {
    core_str_t text;
    if (json_get_str(member(args, "date"), &text) && eutime_day_from_text(text, day)) return true;
    resvtool_fail(run, "date: expected YYYY-MM-DD");
    return false;
}

bool resvtool_arg_bool(const resvtool_run_t *run, const json_value_t *args, const char *name, bool *value) {
    const json_value_t *given = member(args, name);
    if (given == NULL || json_get_bool(given, value)) return true;
    resvtool_fail_arg(run, name, ": expected true or false");
    return false;
}

bool resvtool_arg_offset(const resvtool_run_t *run, const json_value_t *args, resvtool_number_arg_t *offset) {
    const json_value_t *given = member(args, "offset");
    *offset = (resvtool_number_arg_t){given != NULL, 0};
    if (given == NULL || (json_get_i64(given, &offset->value) && offset->value >= 0)) return true;
    resvtool_fail(run, "offset: expected an integer of 0 or more");
    return false;
}

static void put_text_rule(const resvtool_run_t *run, const resvtool_text_rule_t *rule) {
    resvtool_put(run->text, rule->name);
    resvtool_put(run->text, rule->min == 0 ? ": at most " : ": 1 to ");
    resvtool_put_number(run->text, rule->max);
    resvtool_fail(run, " bytes");
}

bool resvtool_arg_text(const resvtool_run_t *run, const json_value_t *args, const resvtool_text_rule_t *rule,
                       bool required, resvtool_text_arg_t *out) {
    const json_value_t *given = member(args, rule->name);
    *out = (resvtool_text_arg_t){given != NULL, {NULL, 0}};
    if (given == NULL && !required) return true;
    if (json_get_str(given, &out->value) && out->value.len >= rule->min && out->value.len <= rule->max) return true;
    put_text_rule(run, rule);
    return false;
}

bool resvtool_arg_party(const resvtool_run_t *run, const json_value_t *args, bool required,
                        resvtool_number_arg_t *party) {
    const json_value_t *given = member(args, "party_size");
    *party = (resvtool_number_arg_t){given != NULL, 0};
    if ((given == NULL && !required) || json_get_i64(given, &party->value)) return true;
    resvtool_put(run->text, "party_size: an integer from ");
    resvtool_put_number(run->text, RESV_PARTY_MIN);
    resvtool_put(run->text, " to ");
    resvtool_put_number(run->text, RESV_PARTY_MAX);
    resvtool_fail(run, "");
    return false;
}

static bool digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool clock_minutes(core_str_t text, int64_t *minutes) {
    const char *at = text.ptr;
    if (text.len != RESVTOOL_ARRIVAL_TEXT_BYTES || at[2] != ':') return false;
    if (!digit(at[0]) || !digit(at[1]) || !digit(at[3]) || !digit(at[4]) || at[3] > '5') return false;
    *minutes = ((at[0] - '0') * 10 + (at[1] - '0')) * MINUTES_PER_HOUR + (at[3] - '0') * 10 + (at[4] - '0');
    return true;
}

bool resvtool_arg_arrival(const resvtool_run_t *run, const json_value_t *args, bool required,
                          resvtool_number_arg_t *arrival) {
    const json_value_t *given = member(args, "arrival");
    core_str_t text;
    *arrival = (resvtool_number_arg_t){given != NULL, 0};
    if (given == NULL && !required) return true;
    if (json_get_str(given, &text) && clock_minutes(text, &arrival->value)) return true;
    resvtool_fail(run, "arrival: expected HH:MM from 00:00 to 23:59");
    return false;
}

static bool lowercase_letters(core_str_t text) {
    return text.len == 2 && text.ptr[0] >= 'a' && text.ptr[0] <= 'z' && text.ptr[1] >= 'a' && text.ptr[1] <= 'z';
}

bool resvtool_arg_language(const resvtool_run_t *run, const json_value_t *args, char lang[2]) {
    const json_value_t *given = member(args, "language");
    core_str_t text = {"en", 2};
    if (given != NULL && !json_get_str(given, &text)) text.len = 0;
    if (lowercase_letters(text)) {
        lang[0] = text.ptr[0];
        lang[1] = text.ptr[1];
        return true;
    }
    resvtool_fail(run, "language: two lowercase letters such as en");
    return false;
}

bool resvtool_values_allowed(const resvtool_run_t *run, const resvtool_number_arg_t *party,
                             const resvtool_number_arg_t *arrival) {
    if (party->given && (party->value < RESV_PARTY_MIN || party->value > RESV_PARTY_MAX)) {
        resvtool_refuse_party(run);
        return false;
    }
    if (arrival->given && arrival->value > RESV_ARRIVAL_LOCAL_MAX) {
        resvtool_refusal(run, "arrival must be between 00:00 and 23:59.");
        return false;
    }
    return true;
}

bool resvtool_known_event(const cal_entry_t *entry) {
    return entry != NULL && entry->core.brand != 0;
}
