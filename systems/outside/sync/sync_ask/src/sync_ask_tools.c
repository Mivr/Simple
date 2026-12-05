#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argpick/argpick.h"
#include "systems/outside/sync/sync_ask/src/sync_ask_glue.h"

enum { SYNC_ASK_FETCH = 0 };

static const char *const sync_ask_system_names[SYNC_ASK_SYSTEMS] = {"pos", "access", "website", "viva"};

static const uint8_t sync_ask_adapters[SYNC_ASK_SYSTEMS] = {SYNC_ADAPTER_ICASH, SYNC_ASK_FETCH, SYNC_ADAPTER_D1,
                                                            SYNC_ADAPTER_VIVA};

static const char *const sync_ask_now_names[] = {"system"};

static const args_keys sync_ask_status_keys = {.names = NULL, .count = 0, .echo = ARGS_ECHO_RAW,
                                               .before = "Bad argument ",
                                               .after = ": get_sync_status takes no arguments."};

static const args_keys sync_ask_now_keys = {.names = sync_ask_now_names, .count = 1, .echo = ARGS_ECHO_RAW,
                                            .before = "Bad argument ", .after = ": sync_now takes only system."};

static const args_keys sync_ask_system_words = {.names = sync_ask_system_names, .count = SYNC_ASK_SYSTEMS,
                                                .echo = ARGS_ECHO_RAW,
                                                .before = "Bad argument system: no outside system is named \"",
                                                .after = "\"; the names are "};

static const args_field sync_ask_system_field = {.name = "system", .missing = NULL,
                                                 .wrong = "Bad argument system: it must be a string.", .bad = NULL,
                                                 .low = 0, .high = 0};

void sync_ask_status(const call_request *call, args_reader *reader, ev_out *out) {
    sync_answered answered = {.call = *call, .outcome = SYNC_OUTCOME_STATUS};
    (void)args_known(reader, &sync_ask_status_keys);
    if (args_failing(reader)) {
        sync_ask_refuse(call, reader, out);
        return;
    }
    sync_ask_answer(&answered, (core_str_t){NULL, 0}, out);
}

static void sync_ask_walk(args_reader *reader) {
    core_str_t system = core_str_from_cstr(sync_ask_now_names[0]);
    core_str_t value = {NULL, 0};
    size_t members = json_len(reader->root);
    for (size_t index = 0; index < members && !args_failing(reader); index++) {
        if (core_str_eq(json_key_at(reader->root, index), system)) {
            (void)args_string(reader, &sync_ask_system_field, &value);
        } else {
            (void)args_known(reader, &sync_ask_now_keys);
        }
    }
}

static bool sync_ask_want(uint8_t adapter, ev_out *out) {
    signin_fetch_now fetch = {.reason = SIGNIN_MANUAL};
    sync_run_wanted wanted = {.adapter = adapter};
    if (adapter == SYNC_ASK_FETCH) return sync_ask_emit_signin_fetch_now(out, &fetch);
    return sync_ask_emit_sync_run_wanted(out, &wanted);
}

static void sync_ask_request(const call_request *call, uint8_t systems, ev_out *out) {
    sync_answered answered = {.call = *call, .outcome = SYNC_OUTCOME_REQUESTED, .systems = systems};
    for (uint8_t index = 0; index < SYNC_ASK_SYSTEMS; index++) {
        if ((systems & (1u << index)) == 0u) continue;
        if (!sync_ask_want(sync_ask_adapters[index], out)) return;
    }
    sync_ask_answer(&answered, (core_str_t){NULL, 0}, out);
}

void sync_ask_now(const call_request *call, args_reader *reader, ev_out *out) {
    argpick_choice choice = {.words = &sync_ask_system_words, .closing = "."};
    args_rc given = ARGS_FAILED;
    sync_ask_walk(reader);
    given = argpick_ascii_word(reader, &sync_ask_system_field, &choice);
    if (args_failing(reader)) {
        sync_ask_refuse(call, reader, out);
        return;
    }
    sync_ask_request(call, given == ARGS_GIVEN ? (uint8_t)(1u << choice.choice) : (uint8_t)SYNC_SYSTEMS_ALL, out);
}
