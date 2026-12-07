#include <string.h>

#include "systems/money/books/recon/tests/recon_model.h"

enum { SIGN_ANY = 0, SIGN_PLUS = 1, SIGN_MINUS = 2, SIGN_ZERO = 3, PRINTABLE_FIRST = 0x20, DELETE_BYTE = 0x7F };
enum { DRAFT_CAP = 1024, MATCH_ID_CAP = 16384, MEMBER_CAP = 40960, SUBJECT_MATCHES = 255 };

static const int64_t AMOUNT_EDGE = 10000000000;

typedef struct model_subject_view {
    bool exists;
    bool usable;
    bool bounded;
    bool correction;
    uint8_t sign;
    int32_t day;
    int64_t bound;
} model_subject_view;

static bool money(uint8_t kind) {
    return kind == BOOKS_MEMBER_LINE || kind == BOOKS_MEMBER_CASH;
}

static bool day_ok(int32_t day) {
    return day >= BOOKS_DAY_MIN && day <= BOOKS_DAY_MAX;
}

static void bounded_by(model_subject_view *view, int64_t signed_bound) {
    view->usable = true;
    view->bounded = true;
    view->sign = signed_bound > 0 ? SIGN_PLUS : SIGN_MINUS;
    view->bound = signed_bound < 0 ? -signed_bound : signed_bound;
}

static void line_view(uint32_t ref, model_subject_view *view) {
    const fuzz_line *line;
    if (ref == 0 || ref > FUZZ_LINES) return;
    line = &fuzz_lines[ref - 1u];
    view->exists = true;
    view->day = fuzz_days(line->date);
    if (line->voided == 0 && line->has_euro != 0 && line->euro_cents != 0) bounded_by(view, line->euro_cents);
}

static void cash_view(uint32_t ref, model_subject_view *view) {
    const fuzz_entry *entry;
    if (ref == 0 || ref > FUZZ_ENTRIES) return;
    entry = &fuzz_entries[ref - 1u];
    view->exists = true;
    view->day = fuzz_days(entry->date);
    view->correction = entry->correction != 0;
    if (entry->voided != 0 || entry->amount_cents <= 0) return;
    bounded_by(view, entry->direction == LEDGER_SHARED_OUT ? -(int64_t)entry->amount_cents : entry->amount_cents);
}

static void document_view(uint8_t kind, uint32_t ref, model_subject_view *view) {
    if (kind == BOOKS_MEMBER_INVOICE && ref >= 1 && ref <= FUZZ_INVOICES) {
        view->exists = true;
        if (fuzz_invoices[ref - 1u].read != 0) bounded_by(view, fuzz_invoices[ref - 1u].signed_gross);
    }
    if (kind == BOOKS_MEMBER_REQUEST && ref >= 1 && ref <= FUZZ_REQUESTS) {
        const fuzz_request *request = &fuzz_requests[ref - 1u];
        view->exists = true;
        if (request->usable == 0) return;
        view->usable = true;
        view->bounded = true;
        view->bound = request->amount_cents;
        view->sign = request->linked != 0 ? SIGN_ZERO : SIGN_PLUS;
    }
}

static uint8_t reason_sign(uint8_t reason) {
    switch (reason) {
    case BOOKS_REASON_FEE:
    case BOOKS_REASON_SALARY:
    case BOOKS_REASON_CONTRIBUTIONS:
    case BOOKS_REASON_OTHER_TAX:
    case BOOKS_REASON_UNDOCUMENTED: return SIGN_PLUS;
    case BOOKS_REASON_CARD_INCOME: return SIGN_MINUS;
    default: return SIGN_ANY;
    }
}

static model_subject_view subject_view(const books_recon_member_added *member) {
    model_subject_view view;
    memset(&view, 0, sizeof view);
    if (member->kind == BOOKS_MEMBER_LINE) line_view(member->ref, &view);
    else if (member->kind == BOOKS_MEMBER_CASH) cash_view(member->ref, &view);
    else if (member->kind == BOOKS_MEMBER_REASON) {
        view.usable = true;
        view.sign = reason_sign(member->reason);
    } else document_view(member->kind, member->ref, &view);
    return view;
}

static bool printable(const char *text, uint32_t length) {
    for (uint32_t position = 0; position < length; position++) {
        unsigned char byte = (unsigned char)text[position];
        if (byte < PRINTABLE_FIRST || byte == DELETE_BYTE) return false;
    }
    return true;
}

static bool note_fits(const books_recon_member_added *member) {
    bool allowed = member->reason == BOOKS_REASON_OWNER || member->reason == BOOKS_REASON_OWN_TRANSFER ||
                   member->reason == BOOKS_REASON_REFUND || member->reason == BOOKS_REASON_UNDOCUMENTED;
    if (member->note_len > MODEL_TEXT_MAX) return false;
    if (member->reason == BOOKS_REASON_OTHER) return member->note_len >= 1;
    return member->note_len == 0 || allowed;
}

static bool undocumented_fits(const books_recon_member_added *member) {
    if (member->reason != BOOKS_REASON_UNDOCUMENTED) return member->undocumented == 0;
    return member->undocumented >= BOOKS_UNDOCUMENTED_SHIFT_PAY && member->undocumented <= BOOKS_UNDOCUMENTED_OTHER;
}

static bool shift_pay(const books_recon_member_added *member) {
    return member->reason == BOOKS_REASON_UNDOCUMENTED && member->undocumented == BOOKS_UNDOCUMENTED_SHIFT_PAY;
}

static bool night_fits(const books_recon_member_added *member) {
    if (member->reason == BOOKS_REASON_CARD_INCOME || shift_pay(member)) return day_ok(member->night);
    if (member->reason == BOOKS_REASON_SALARY) return member->night == 0 || day_ok(member->night);
    return member->night == 0;
}

static bool reason_fields(const books_recon_member_added *member) {
    if (member->reason < BOOKS_REASON_FEE || member->reason > BOOKS_REASON_COUNT_DIFFERENCE) return false;
    if (member->ref != 0 || !undocumented_fits(member) || !note_fits(member) || !night_fits(member)) return false;
    if (shift_pay(member)) return member->payee != 0;
    return member->payee == 0 || member->reason == BOOKS_REASON_SALARY;
}

static bool zero_bytes(const uint8_t *bytes, uint32_t count) {
    for (uint32_t position = 0; position < count; position++) {
        if (bytes[position] != 0) return false;
    }
    return true;
}

static bool amount_fits(int64_t amount) {
    return amount <= AMOUNT_EDGE && amount >= -AMOUNT_EDGE;
}

static bool header_fits(const fuzz_input *input) {
    const books_recon_member_added *member = &input->member;
    bool text_ok = input->text_length == member->note_len && printable(input->text, input->text_length);
    if (member->kind < BOOKS_MEMBER_LINE || member->kind > BOOKS_MEMBER_REASON) return false;
    if (member->person == 0 || input->seconds <= 0 || member->text_missing != 0) return false;
    return zero_bytes(member->reserved, sizeof member->reserved) && amount_fits(member->amount_cents) && text_ok;
}

static bool subject_fields(const books_recon_member_added *member) {
    if (member->reason != 0 || member->undocumented != 0 || member->note_len != 0) return false;
    if (member->night != 0 || member->payee != 0 || member->ref == 0) return false;
    return member->amount_cents != 0 || member->kind == BOOKS_MEMBER_REQUEST;
}

static uint8_t field_problem(const fuzz_input *input) {
    const books_recon_member_added *member = &input->member;
    bool fits;
    if (!header_fits(input)) return BOOKS_RECON_REJECT_BAD_FIELD;
    if (member->kind == BOOKS_MEMBER_REASON) fits = member->amount_cents != 0 && reason_fields(member);
    else fits = subject_fields(member);
    return fits ? MODEL_VALID : BOOKS_RECON_REJECT_BAD_FIELD;
}

static bool drafted(const model_view *view, uint32_t match) {
    return match > view->book->n_matches && match - view->book->n_matches <= view->step->opened;
}

static bool known(const model_view *view, uint32_t match) {
    return model_match_of(view->book, match) != NULL || drafted(view, match);
}

static bool live(const model_view *view, uint32_t match) {
    const model_match *record = model_match_of(view->book, match);
    return (record != NULL && !record->dissolved) || drafted(view, match);
}

static uint32_t members_in(const model_view *view, uint32_t match) {
    const model_match *record = model_match_of(view->book, match);
    uint32_t count = record == NULL ? 0 : record->members;
    for (uint32_t position = 0; position < view->step->count; position++) {
        if (view->step->members[position].match == match) count++;
    }
    return count;
}

static int32_t month_of(const model_view *view, uint32_t match) {
    const model_match *record = model_match_of(view->book, match);
    if (record != NULL) return record->month;
    for (uint32_t position = 0; position < view->step->count; position++) {
        if (view->step->members[position].match == match) return fuzz_month_first(view->step->members[position].night);
    }
    return 0;
}

static bool held_already(const model_view *view, const books_recon_member_added *member) {
    for (uint32_t position = 0; position < view->book->n_members; position++) {
        const model_member *held = &view->book->members[position];
        if (held->match == member->match && recon_model_same(held, member)) return true;
    }
    for (uint32_t position = 0; position < view->step->count; position++) {
        const model_member *held = &view->step->members[position];
        if (held->match == member->match && recon_model_same(held, member)) return true;
    }
    return false;
}

static bool note_taken(const model_view *view, uint32_t match) {
    const model_match *record = model_match_of(view->book, match);
    if (record != NULL && record->text_state[0] != MODEL_TEXT_EMPTY) return true;
    for (uint32_t position = 0; position < view->step->count; position++) {
        if (view->step->members[position].match == match && view->step->members[position].note_len > 0) return true;
    }
    return false;
}

static bool subject_kind(uint8_t kind) {
    return kind >= BOOKS_MEMBER_LINE && kind <= BOOKS_MEMBER_REQUEST;
}

static bool same_subject(const model_member *held, uint8_t kind, uint32_t ref) {
    return subject_kind(kind) && held->kind == kind && held->ref == ref;
}

static bool allocated_with_step(const model_view *view, uint8_t kind, uint32_t ref, int64_t *sum) {
    int64_t total = model_allocated(view->book, kind, ref);
    for (uint32_t position = 0; position < view->step->count; position++) {
        const model_member *held = &view->step->members[position];
        if (same_subject(held, kind, ref) && !model_add_checked(total, held->amount, &total)) return false;
    }
    *sum = total;
    return true;
}

static uint32_t holders(const model_view *view, uint8_t kind, uint32_t ref) {
    uint32_t count = 0;
    for (uint32_t position = 0; position < view->book->n_members; position++) {
        const model_member *held = &view->book->members[position];
        const model_match *match = model_match_of(view->book, held->match);
        if (same_subject(held, kind, ref) && match != NULL && !match->dissolved) count++;
    }
    for (uint32_t position = 0; position < view->step->count; position++) {
        if (same_subject(&view->step->members[position], kind, ref)) count++;
    }
    return count;
}

static uint32_t pool_free(const model_view *view) {
    uint32_t free_bytes = MODEL_POOL_BYTES - view->book->pool_used;
    for (uint32_t position = 0; position < view->step->count; position++) {
        uint8_t length = view->step->members[position].note_len;
        free_bytes = free_bytes > length ? free_bytes - length : 0;
    }
    return free_bytes;
}

static bool closed_day(const model_view *view, int32_t day) {
    int32_t month = fuzz_month_first(day);
    for (uint32_t position = 0; position < view->closed_count; position++) {
        if (month != 0 && view->closed[position] == month) return true;
    }
    return false;
}

static bool touches_closed(const model_view *view, uint32_t match) {
    for (uint32_t position = 0; position < view->book->n_members; position++) {
        const model_member *held = &view->book->members[position];
        if (held->match == match && money(held->kind) && closed_day(view, held->night)) return true;
    }
    return false;
}

static bool cash_correction(uint8_t kind, uint32_t ref) {
    if (kind != BOOKS_MEMBER_CASH) return !money(kind);
    return ref >= 1 && ref <= FUZZ_ENTRIES && fuzz_entries[ref - 1u].correction != 0;
}

static bool all_corrections(const model_view *view, uint32_t match) {
    for (uint32_t position = 0; position < view->book->n_members; position++) {
        const model_member *held = &view->book->members[position];
        if (held->match == match && !cash_correction(held->kind, held->ref)) return false;
    }
    for (uint32_t position = 0; position < view->step->count; position++) {
        const model_member *held = &view->step->members[position];
        if (held->match == match && !cash_correction(held->kind, held->ref)) return false;
    }
    return true;
}

static bool difference_in(const model_view *view, uint32_t match) {
    for (uint32_t position = 0; position < view->book->n_members; position++) {
        const model_member *held = &view->book->members[position];
        if (held->match == match && held->kind == BOOKS_MEMBER_REASON &&
            held->reason == BOOKS_REASON_COUNT_DIFFERENCE) {
            return true;
        }
    }
    for (uint32_t position = 0; position < view->step->count; position++) {
        const model_member *held = &view->step->members[position];
        if (held->match == match && held->kind == BOOKS_MEMBER_REASON &&
            held->reason == BOOKS_REASON_COUNT_DIFFERENCE) {
            return true;
        }
    }
    return false;
}

static uint8_t known_problem(const model_view *view, const books_recon_member_added *member,
                             const model_subject_view *subject) {
    if (member->match == 0 && !money(member->kind)) return BOOKS_RECON_REJECT_NO_MONEY;
    if (member->match != 0 && !known(view, member->match)) return BOOKS_RECON_REJECT_UNKNOWN;
    if (subject_kind(member->kind) && !subject->exists) return BOOKS_RECON_REJECT_UNKNOWN;
    return MODEL_VALID;
}

static uint8_t held_problem(const model_view *view, const books_recon_member_added *member,
                            const model_subject_view *subject) {
    uint8_t problem = known_problem(view, member, subject);
    if (problem != MODEL_VALID || member->match == 0) return problem;
    if (!live(view, member->match)) return BOOKS_RECON_REJECT_DISSOLVED;
    if (members_in(view, member->match) >= MODEL_MATCH_MEMBERS) return BOOKS_RECON_REJECT_MATCH_FULL;
    return held_already(view, member) ? BOOKS_RECON_REJECT_TWICE : MODEL_VALID;
}

static bool difference_fits(const model_view *view, const books_recon_member_added *member,
                            const model_subject_view *subject) {
    if (member->match == 0) return true;
    if (member->kind == BOOKS_MEMBER_REASON && member->reason == BOOKS_REASON_COUNT_DIFFERENCE) {
        return all_corrections(view, member->match);
    }
    if (!money(member->kind) || !difference_in(view, member->match)) return true;
    return member->kind == BOOKS_MEMBER_CASH && subject->correction;
}

static bool sign_fits(uint8_t sign, int64_t amount) {
    if (sign == SIGN_PLUS) return amount > 0;
    if (sign == SIGN_MINUS) return amount < 0;
    if (sign == SIGN_ZERO) return amount == 0;
    return amount != 0;
}

static bool bound_fits(const model_view *view, const books_recon_member_added *member,
                       const model_subject_view *subject) {
    int64_t allocated = 0, total = 0;
    if (!subject->bounded) return true;
    if (!allocated_with_step(view, member->kind, member->ref, &allocated)) return false;
    if (!model_add_checked(allocated, member->amount_cents, &total)) return false;
    return total <= subject->bound && total >= -subject->bound;
}

static uint8_t value_problem(const model_view *view, const books_recon_member_added *member,
                             const model_subject_view *subject) {
    if (!subject->usable || !difference_fits(view, member, subject)) return BOOKS_RECON_REJECT_NOT_USABLE;
    if (money(member->kind) && !day_ok(subject->day)) return BOOKS_RECON_REJECT_NOT_USABLE;
    if (!sign_fits(subject->sign, member->amount_cents)) return BOOKS_RECON_REJECT_SIGN;
    return bound_fits(view, member, subject) ? MODEL_VALID : BOOKS_RECON_REJECT_OVER;
}

static int32_t next_month(int32_t month) {
    if (month == 0) return 0;
    return fuzz_month_first(month + 31);
}

static uint8_t month_problem(const model_view *view, const books_recon_member_added *member,
                             const model_subject_view *subject) {
    if (money(member->kind) && member->match != 0) {
        int32_t month = fuzz_month_first(subject->day), opened = month_of(view, member->match);
        if (month != opened && month != next_month(opened)) return BOOKS_RECON_REJECT_SPAN;
    }
    if (money(member->kind) && closed_day(view, subject->day)) return BOOKS_RECON_REJECT_CLOSED;
    return touches_closed(view, member->match) ? BOOKS_RECON_REJECT_CLOSED : MODEL_VALID;
}

static uint8_t room_problem(const model_view *view, const books_recon_member_added *member) {
    if (view->step->count >= DRAFT_CAP) return BOOKS_RECON_REJECT_FULL;
    if (member->match == 0 && view->book->n_matches + view->step->opened >= MATCH_ID_CAP) {
        return BOOKS_RECON_REJECT_FULL;
    }
    if (view->book->n_members + view->step->count >= MEMBER_CAP) return BOOKS_RECON_REJECT_FULL;
    if (subject_kind(member->kind) && holders(view, member->kind, member->ref) >= SUBJECT_MATCHES) {
        return BOOKS_RECON_REJECT_FULL;
    }
    return pool_free(view) < member->note_len ? BOOKS_RECON_REJECT_TEXTS_FULL : MODEL_VALID;
}

static uint8_t note_problem(const model_view *view, const books_recon_member_added *member) {
    if (member->note_len == 0 || !known(view, member->match)) return MODEL_VALID;
    return note_taken(view, member->match) ? BOOKS_RECON_REJECT_BAD_FIELD : MODEL_VALID;
}

static uint8_t checked_problem(const model_view *view, const fuzz_input *input, const model_subject_view *subject) {
    const books_recon_member_added *member = &input->member;
    uint8_t problem = field_problem(input);
    if (problem == MODEL_VALID) problem = note_problem(view, member);
    if (problem == MODEL_VALID) problem = held_problem(view, member, subject);
    if (problem == MODEL_VALID) problem = value_problem(view, member, subject);
    if (problem == MODEL_VALID) problem = month_problem(view, member, subject);
    if (problem == MODEL_VALID) problem = room_problem(view, member);
    return problem;
}

uint8_t model_check_member(const model_view *view, const fuzz_input *input, books_recon_member_added *fact) {
    const books_recon_member_added *member = &input->member;
    model_subject_view subject = subject_view(member);
    uint8_t problem = checked_problem(view, input, &subject);
    if (problem != MODEL_VALID) return problem;
    *fact = *member;
    if (fact->match == 0) fact->match = view->book->n_matches + view->step->opened + 1u;
    if (money(fact->kind)) fact->night = subject.day;
    return MODEL_VALID;
}

static bool dissolve_fits(const fuzz_input *input) {
    const books_recon_dissolved *dissolved = &input->dissolved;
    bool text_ok = input->text_length == dissolved->reason_len && printable(input->text, input->text_length);
    if (dissolved->person == 0 || input->seconds <= 0) return false;
    if (dissolved->reason_len == 0 || dissolved->reason_len > MODEL_TEXT_MAX) return false;
    return dissolved->text_missing == 0 && text_ok && zero_bytes(dissolved->reserved, sizeof dissolved->reserved);
}

uint8_t model_check_dissolve(const model_view *view, const fuzz_input *input) {
    const books_recon_dissolved *dissolved = &input->dissolved;
    const model_match *match = model_match_of(view->book, dissolved->match);
    if (!dissolve_fits(input)) return BOOKS_RECON_REJECT_BAD_FIELD;
    if (match == NULL) return BOOKS_RECON_REJECT_UNKNOWN;
    if (match->dissolved) return BOOKS_RECON_REJECT_DISSOLVED;
    if (touches_closed(view, dissolved->match)) return BOOKS_RECON_REJECT_CLOSED;
    return MODEL_POOL_BYTES - view->book->pool_used < dissolved->reason_len ? BOOKS_RECON_REJECT_TEXTS_FULL
                                                                            : MODEL_VALID;
}

bool model_step_add(model_step *step, const model_book *book, const books_recon_member_added *fact) {
    if (step->count >= MODEL_PENDING) return false;
    if (fact->match > book->n_matches + step->opened) step->opened++;
    step->members[step->count++] = (model_member){.match = fact->match, .ref = fact->ref, .night = fact->night,
                                                  .payee = fact->payee, .person = fact->person,
                                                  .amount = fact->amount_cents, .kind = fact->kind,
                                                  .reason = fact->reason, .undocumented = fact->undocumented,
                                                  .note_len = fact->note_len};
    return true;
}
