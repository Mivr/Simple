#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/venue/staff/ask_shifts/src/ask_shifts_glue.h"

static const char *const ask_shifts_set_names[] = {"id", "name", "pay_cents"};

static const args_keys ask_shifts_set_keys = {.names = ask_shifts_set_names, .count = 3,
                                              .echo = ARGS_ECHO_QUESTION, .before = "unknown argument ",
                                              .after = "; the arguments are id, name, pay_cents"};

static const char ask_shifts_bad_name[] =
    "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end";

static const args_field ask_shifts_id_field = {.name = "id", .missing = NULL,
                                               .wrong = "id must be an integer from 1 to 32", .bad = NULL,
                                               .low = 1, .high = SHIFTS_POSITIONS_CAP};

static const args_field ask_shifts_name_field = {.name = "name", .missing = NULL, .wrong = ask_shifts_bad_name,
                                                 .bad = NULL, .low = 0, .high = 0};

_Static_assert(SHIFTS_NAME_BYTES == 24 && SHIFTS_POSITIONS_CAP == 32, "the set_position texts say 24 and 32");
_Static_assert(SHIFTS_NAME_BYTES == STAFF_NAME_BYTES, "the request carries the whole name field");

typedef struct ask_shifts_position_args {
    uint8_t number;
    bool pay_given;
    int32_t pay_cents;
    core_str_t name;
} ask_shifts_position_args;

static void ask_shifts_read_id(const ask_shifts_run *run, uint8_t *number) {
    uint64_t read = 0;
    if (args_u64(run->reader, &ask_shifts_id_field, &read) != ARGS_GIVEN) return;
    *number = (uint8_t)read;
    if (shifts_position_of(run->state.roster, *number) == NULL) args_fail(run->reader, "id: no position with that id");
}

static void ask_shifts_position_read(const ask_shifts_run *run, ask_shifts_position_args *args) {
    args->pay_cents = SHIFTS_NO_PAY;
    ask_shifts_read_id(run, &args->number);
    (void)argtext_position_name(run->reader, &ask_shifts_name_field, &args->name);
    ask_shifts_pay(run, &args->pay_given, &args->pay_cents);
    if (args_failing(run->reader)) return;
    if (args->number == 0u && args->name.len == 0u) {
        args_fail(run->reader, "give name, or id");
    } else if (args->number != 0u && args->name.len == 0u && !args->pay_given) {
        args_fail(run->reader, "give name or pay_cents to change");
    }
}

static void ask_shifts_name_into(staff_put_position *put, core_str_t name) {
    memset(put->name, 0, sizeof put->name);
    if (name.len == 0u) return;
    memcpy(put->name, name.ptr, name.len < sizeof put->name ? name.len : sizeof put->name);
}

static void ask_shifts_existing(const ask_shifts_run *run, const ask_shifts_position_args *args,
                                staff_put_position *put) {
    const shifts_position *held = shifts_position_of(run->state.roster, put->position);
    if (held != NULL) {
        put->pay_cents = held->pay_cents;
        memcpy(put->name, held->name, sizeof put->name);
    }
    if (ask_shifts_given(run, "id") && args->name.len != 0u) ask_shifts_name_into(put, args->name);
    if (args->pay_given) put->pay_cents = args->pay_cents;
}

static void ask_shifts_unchanged(const ask_shifts_run *run, uint8_t position) {
    staff_answered_shifts answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *run->call;
    answered.outcome = STAFF_OUTCOME_UNCHANGED;
    answered.position = position;
    ask_shifts_answer(&answered, (core_str_t){NULL, 0}, run->out);
}

void ask_shifts_set_position(const ask_shifts_run *run) {
    ask_shifts_position_args args;
    staff_put_position put;
    memset(&args, 0, sizeof args);
    memset(&put, 0, sizeof put);
    if (!ask_shifts_begin(run, &ask_shifts_set_keys)) return;
    ask_shifts_position_read(run, &args);
    if (ask_shifts_refused(run)) return;
    put.call = *run->call;
    put.position = args.number != 0u ? args.number : shifts_position_by_name(run->state.roster, args.name);
    if (put.position != 0u && !args.pay_given && !ask_shifts_given(run, "id")) {
        ask_shifts_unchanged(run, put.position);
        return;
    }
    put.pay_cents = args.pay_cents;
    ask_shifts_name_into(&put, args.name);
    if (put.position != 0u) ask_shifts_existing(run, &args, &put);
    (void)ask_shifts_emit_staff_shifts_put_position(run->out, &put);
}
