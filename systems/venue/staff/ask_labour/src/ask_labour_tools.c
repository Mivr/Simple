#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argpick/argpick.h"
#include "systems/venue/staff/ask_labour/src/ask_labour_glue.h"

static const char *const ask_labour_contract_names[] = {
    "contract",      "person",        "kind",         "daily_hours",  "start_date", "end_date", "reference_months",
    "period_start",  "break_minutes", "register_date", "medical_date", "night_worker", "position"};
static const char *const ask_labour_role_names[] = {"position", "role"};
static const char *const ask_labour_role_words[] = {"none", "bar", "door"};
static const char *const ask_labour_export_names[] = {"month", "part", "offset"};
static const char *const ask_labour_part_words[] = {"schedule", "hours"};

static const args_keys ask_labour_no_keys = {.echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ", .after = "."};

static const args_keys ask_labour_contract_keys = {.names = ask_labour_contract_names, .count = 13,
                                                   .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                                   .after = "."};

static const args_keys ask_labour_role_keys = {.names = ask_labour_role_names, .count = 2, .echo = ARGS_ECHO_QUESTION,
                                               .before = "unknown argument: ", .after = "."};

static const args_keys ask_labour_export_keys = {.names = ask_labour_export_names, .count = 3,
                                                 .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                                                 .after = "."};

static const args_keys ask_labour_roles = {.names = ask_labour_role_words, .count = 3};
static const args_keys ask_labour_parts = {.names = ask_labour_part_words, .count = 2};

static const args_field ask_labour_role_field = {.name = "role", .missing = "role: required.",
                                                 .wrong = "role: give bar, door or none."};

static const args_field ask_labour_part_field = {.name = "part", .missing = "part: required.",
                                                 .wrong = "part: give schedule or hours."};

_Static_assert(STAFF_ROLE_NONE == 0 && STAFF_ROLE_BAR == 1 && STAFF_ROLE_DOOR == 2, "the role words are roles 0 to 2");
_Static_assert(STAFF_PART_SCHEDULE == 1 && STAFF_PART_HOURS == 2, "the part words are parts 1 and 2");

void ask_labour_list_contracts(const ask_labour_run *run) {
    staff_answered_records answered = {.outcome = STAFF_OUTCOME_READ};
    if (!ask_labour_begin(run, &ask_labour_no_keys)) return;
    ask_labour_records(run, &answered);
}

static staff_put_contract ask_labour_request_of(const ask_labour_run *run, const staff_contract *merged) {
    staff_put_contract put = {.call = *run->call, .contract = merged->contract, .kind = merged->kind,
                              .reference_months = merged->reference_months, .person = merged->person,
                              .start_day = merged->start_day, .end_day = merged->end_day,
                              .daily_minutes = merged->daily_minutes, .break_minutes = merged->break_minutes,
                              .flags = merged->flags, .register_day = merged->register_day,
                              .medical_day = merged->medical_day, .period_start_day = merged->period_start_day,
                              .position = merged->position};
    return put;
}

void ask_labour_set_contract(const ask_labour_run *run) {
    ask_labour_contract_args args;
    staff_contract merged;
    staff_put_contract put;
    memset(&args, 0, sizeof args);
    if (!ask_labour_begin(run, &ask_labour_contract_keys)) return;
    ask_labour_contract_read(run, &args);
    ask_labour_contract_merge(run, &args, &merged);
    ask_labour_contract_checks(run, &args, &merged);
    if (ask_labour_refused(run) || ask_labour_overlap_refused(run, &merged)) return;
    put = ask_labour_request_of(run, &merged);
    (void)ask_labour_emit_staff_contracts_put(run->out, &put);
}

void ask_labour_set_role(const ask_labour_run *run) {
    argpick_choice choice = {.words = &ask_labour_roles};
    staff_put_role put;
    memset(&put, 0, sizeof put);
    if (!ask_labour_begin(run, &ask_labour_role_keys)) return;
    ask_labour_position(run, true, &put.position);
    (void)argpick_exact_word(run->reader, &ask_labour_role_field, &choice);
    if (ask_labour_refused(run)) return;
    put.call = *run->call;
    put.role = choice.choice;
    (void)ask_labour_emit_staff_contracts_put_role(run->out, &put);
}

void ask_labour_export(const ask_labour_run *run) {
    argpick_choice choice = {.words = &ask_labour_parts};
    staff_answered_records answered = {.outcome = STAFF_OUTCOME_READ};
    if (!ask_labour_begin(run, &ask_labour_export_keys)) return;
    (void)ask_labour_month(run, "month", true, &answered.month_day);
    (void)argpick_exact_word(run->reader, &ask_labour_part_field, &choice);
    ask_labour_offset(run, &answered.offset);
    if (ask_labour_refused(run)) return;
    answered.part = (uint8_t)(choice.choice + STAFF_PART_SCHEDULE);
    ask_labour_records(run, &answered);
}
