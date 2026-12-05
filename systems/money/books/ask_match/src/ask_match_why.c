#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_match/src/ask_match_glue.h"

static const char ask_match_reason_text[] =
    "reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, "
    "other_tax or count_difference.";
static const char ask_match_class_text[] = "class: give shift_pay, purchase or other.";
static const char ask_match_payee_text[] = "payee: give a person id or email from people.";
static const char ask_match_note_text[] = "note: give 1 to 160 bytes of text without line breaks.";

static const args_field ask_match_reason_field = {.name = "reason", .wrong = ask_match_reason_text};
static const args_field ask_match_class_field = {.name = "class", .wrong = ask_match_class_text};
static const args_field ask_match_night_field = {
    .name = "night", .wrong = "night: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."};
static const args_field ask_match_payee_field = {.name = "payee", .wrong = ask_match_payee_text, .low = 1,
                                                 .high = BOOKS_PAYEE_MAX};
static const args_field ask_match_note_field = {.name = "note", .wrong = ask_match_note_text, .low = 1,
                                                .high = BOOKS_NOTE_MAX};
static const args_field ask_match_each_field = {.name = "each", .wrong = "each: give true or false."};

static void ask_match_reason(const ask_match_run *run, books_match *request) {
    core_str_t word = {NULL, 0};
    if (args_string(run->reader, &ask_match_reason_field, &word) != ARGS_GIVEN) return;
    if (!recon_reason_from_name(word, &request->reason)) args_fail(run->reader, ask_match_reason_text);
}

static void ask_match_class(const ask_match_run *run, books_match *request) {
    core_str_t word = {NULL, 0};
    if (args_string(run->reader, &ask_match_class_field, &word) != ARGS_GIVEN) return;
    if (!recon_undocumented_from_name(word, &request->undocumented)) args_fail(run->reader, ask_match_class_text);
}

static uint32_t ask_match_payee_of(const ask_match_run *run, const args_ref *given) {
    if (given->by_name != 0u) return money_venue_person_by_email(run->reads->venue, given->name);
    if (!money_venue_person_exists(run->reads->venue, (uint32_t)given->number)) return 0;
    return (uint32_t)given->number;
}

static void ask_match_payee(const ask_match_run *run, books_match *request) {
    args_ref given;
    memset(&given, 0, sizeof given);
    if (argpick_payee(run->reader, &ask_match_payee_field, &given) != ARGS_GIVEN) return;
    request->payee = ask_match_payee_of(run, &given);
    if (request->payee == 0u) args_fail(run->reader, ask_match_payee_text);
}

static void ask_match_note(const ask_match_run *run, books_match *request) {
    core_str_t note = {NULL, 0};
    if (argtext_printable(run->reader, &ask_match_note_field, &note) != ARGS_GIVEN) return;
    memcpy(request->note, note.ptr, note.len);
    request->note_len = (uint8_t)note.len;
}

void ask_match_why(const ask_match_run *run, ask_match_plan *plan) {
    bool each = false;
    ask_match_reason(run, &plan->request);
    ask_match_class(run, &plan->request);
    (void)argday_day_2000(run->reader, &ask_match_night_field, &plan->request.night);
    ask_match_payee(run, &plan->request);
    ask_match_note(run, &plan->request);
    if (args_bool(run->reader, &ask_match_each_field, &each) == ARGS_GIVEN) plan->request.each = each ? 1u : 0u;
}

static bool ask_match_shift_pay(const books_match *request) {
    return request->reason == BOOKS_REASON_UNDOCUMENTED && request->undocumented == BOOKS_UNDOCUMENTED_SHIFT_PAY;
}

static bool ask_match_note_allowed(uint8_t reason) {
    return reason == BOOKS_REASON_OTHER || reason == BOOKS_REASON_OWNER || reason == BOOKS_REASON_OWN_TRANSFER ||
           reason == BOOKS_REASON_REFUND || reason == BOOKS_REASON_UNDOCUMENTED;
}

static void ask_match_note_rule(const ask_match_run *run, const books_match *request) {
    core_str_t name;
    if (request->note_len == 0u || ask_match_note_allowed(request->reason)) return;
    if (request->reason == 0u) {
        args_fail(run->reader, "note: not without a reason.");
        return;
    }
    name = recon_reason_name(request->reason);
    args_fail(run->reader, "note: not with reason ");
    core_buf_put_str(run->reader->text, name);
    core_buf_put_str(run->reader->text, core_str_from_cstr("."));
}

static bool ask_match_class_rule(const ask_match_run *run, const books_match *request) {
    if (request->undocumented != 0u && request->reason != BOOKS_REASON_UNDOCUMENTED) {
        args_fail(run->reader, "class: only with reason undocumented.");
        return false;
    }
    if (request->reason == BOOKS_REASON_UNDOCUMENTED && request->undocumented == 0u) {
        args_fail(run->reader, "class: required with reason undocumented.");
        return false;
    }
    return true;
}

void ask_match_why_rules(const ask_match_run *run, const ask_match_plan *plan) {
    const books_match *request = &plan->request;
    if (args_failing(run->reader) || !ask_match_class_rule(run, request)) return;
    if (request->night != 0 && request->reason != BOOKS_REASON_CARD_INCOME && !ask_match_shift_pay(request)) {
        args_fail(run->reader, "night: only with card_income or shift_pay.");
    } else if (request->payee != 0u && request->reason != BOOKS_REASON_SALARY && !ask_match_shift_pay(request)) {
        args_fail(run->reader, "payee: only with shift_pay or salary.");
    } else {
        ask_match_note_rule(run, request);
    }
}
