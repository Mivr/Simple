#include "systems/club/books/booktool/src/booktool_match.h"

enum { PERSON_ID_MAX = 1000000000 };

static bool read_reason(const json_value_t *args, booktool_why_t *why, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "reason");
    core_str_t word;
    if (given == NULL) return true;
    if (json_get_str(given, &word) && recon_reason_from_name(word, &why->reason)) return true;
    return booktool_fail(text, "reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, "
                               "undocumented, other, vat, other_tax or count_difference.");
}

static bool read_class(const json_value_t *args, booktool_why_t *why, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "class");
    core_str_t word;
    if (given == NULL) return true;
    if (json_get_str(given, &word) && recon_undocumented_from_name(word, &why->undocumented)) return true;
    return booktool_fail(text, "class: give shift_pay, purchase or other.");
}

static uint32_t payee_of(const booktool_run_t *run, const json_value_t *given) {
    core_str_t email;
    uint32_t person = 0;
    if (run->people == NULL) return 0;
    if (json_type(given) == JSON_STRING) {
        return json_get_str(given, &email) && email.len > 0 ? people_by_email(run->people, email) : 0;
    }
    if (!booktool_whole_number(given, 1, PERSON_ID_MAX, &person) || !people_exists(run->people, person)) return 0;
    return person;
}

static bool read_payee(const booktool_run_t *run, const json_value_t *args, booktool_why_t *why, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "payee");
    if (given == NULL) return true;
    why->payee = payee_of(run, given);
    if (why->payee != 0) return true;
    return booktool_fail(text, "payee: give a person id or email from people.");
}

static bool read_note(const json_value_t *args, booktool_why_t *why, core_buf_t *text) {
    const json_value_t *given = booktool_arg(args, "note");
    core_str_t note;
    if (given == NULL) return true;
    if (json_get_str(given, &note) && note.len > 0 && note.len <= RECON_NOTE_MAX && booktool_printable(note)) {
        why->note = note;
        return true;
    }
    return booktool_fail(text, "note: give 1 to 160 bytes of text without line breaks.");
}

bool booktool_read_why(const booktool_run_t *run, const json_value_t *args, booktool_why_t *why, core_buf_t *text) {
    if (!read_reason(args, why, text) || !read_class(args, why, text)) return false;
    if (booktool_arg_day(args, "night", "night", &why->night, text) == BOOKTOOL_ARG_BAD) return false;
    return read_payee(run, args, why, text) && read_note(args, why, text);
}

static bool shift_pay(const booktool_why_t *why) {
    return why->reason == RECON_REASON_UNDOCUMENTED && why->undocumented == RECON_UNDOCUMENTED_SHIFT_PAY;
}

static bool note_allowed(uint8_t reason) {
    return reason == RECON_REASON_OTHER || reason == RECON_REASON_OWNER || reason == RECON_REASON_OWN_TRANSFER ||
           reason == RECON_REASON_REFUND || reason == RECON_REASON_UNDOCUMENTED;
}

static bool class_rules(const booktool_why_t *why, core_buf_t *text) {
    if (why->undocumented != 0 && why->reason != RECON_REASON_UNDOCUMENTED) {
        return booktool_fail(text, "class: only with reason undocumented.");
    }
    if (why->reason == RECON_REASON_UNDOCUMENTED && why->undocumented == 0) {
        return booktool_fail(text, "class: required with reason undocumented.");
    }
    return true;
}

static bool note_rule(const booktool_why_t *why, core_buf_t *text) {
    if (why->note.len == 0 || note_allowed(why->reason)) return true;
    if (why->reason == 0) return booktool_fail(text, "note: not without a reason.");
    booktool_put(text, "note: not with reason ");
    core_buf_put_str(text, recon_reason_name(why->reason));
    return booktool_fail(text, ".");
}

bool booktool_why_rules(const json_value_t *args, const booktool_why_t *why, core_buf_t *text) {
    (void)args;
    if (!class_rules(why, text)) return false;
    if (why->night != 0 && why->reason != RECON_REASON_CARD_INCOME && !shift_pay(why)) {
        return booktool_fail(text, "night: only with card_income or shift_pay.");
    }
    if (why->payee != 0 && why->reason != RECON_REASON_SALARY && !shift_pay(why)) {
        return booktool_fail(text, "payee: only with shift_pay or salary.");
    }
    return note_rule(why, text);
}
