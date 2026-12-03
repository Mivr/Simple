#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

enum { RESERVATIONS_ASK_OFFSET_LINE = 80 };

static const char *const reservations_ask_list_names[] = {"event_id", "date", "include_cancelled", "offset"};

static const args_keys reservations_ask_list_keys = {.names = reservations_ask_list_names, .count = 4,
                                                     .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ",
                                                     .after = ""};

static const args_field reservations_ask_cancelled_field = {.name = "include_cancelled", .missing = NULL,
                                                            .wrong = "include_cancelled: expected true or false",
                                                            .bad = NULL, .low = 0, .high = 0};

static const args_field reservations_ask_offset_field = {.name = "offset", .missing = NULL,
                                                         .wrong = "offset: expected an integer of 0 or more", .bad = NULL,
                                                         .low = 0, .high = INT64_MAX};

static void reservations_ask_offset_fits(const reservations_ask_run *run, const reservations_ask_target *target,
                                         bool with_cancelled, int64_t offset) {
    uint64_t total = reservations_ask_matching(run, target, with_cancelled);
    uint64_t highest = total > 0u ? total - 1u : 0u;
    char storage[RESERVATIONS_ASK_OFFSET_LINE];
    core_buf_t line;
    if ((uint64_t)offset <= highest) return;
    (void)core_buf_init(&line, storage, sizeof storage);
    core_buf_put_str(&line, core_str_from_cstr("offset: expected an integer from 0 to "));
    core_buf_put_u64(&line, highest);
    args_fail(run->reader, core_buf_cstr(&line));
}

static void reservations_ask_listed(const reservations_ask_run *run, const reservations_ask_target *target,
                                    bool with_cancelled, int64_t offset) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_READ, .target = target->target};
    if (target->target == RESERVATIONS_TARGET_EVENT) memcpy(answered.event, target->event, RESERVATIONS_ID_BYTES);
    if (target->target == RESERVATIONS_TARGET_NIGHT) answered.night = target->night;
    answered.include_cancelled = with_cancelled ? 1u : 0u;
    answered.offset = (uint32_t)offset;
    reservations_ask_read(run, &answered);
}

void reservations_ask_list(const reservations_ask_run *run) {
    reservations_ask_target target = {.target = RESERVATIONS_TARGET_NONE};
    bool with_cancelled = false;
    int64_t offset = 0;
    (void)args_known(run->reader, &reservations_ask_list_keys);
    reservations_ask_target_of(run, &target);
    (void)args_bool(run->reader, &reservations_ask_cancelled_field, &with_cancelled);
    (void)args_i64(run->reader, &reservations_ask_offset_field, &offset);
    if (!args_failing(run->reader)) reservations_ask_offset_fits(run, &target, with_cancelled, offset);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    reservations_ask_listed(run, &target, with_cancelled, offset);
}

void reservations_ask_get(const reservations_ask_run *run) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_READ};
    (void)args_known(run->reader, &reservations_ask_get_keys);
    reservations_ask_reservation(run, answered.reservation);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    reservations_ask_read(run, &answered);
}
