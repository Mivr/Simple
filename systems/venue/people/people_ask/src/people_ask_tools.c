#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/venue/people/people_ask/src/people_ask_glue.h"

typedef struct people_ask_texts {
    core_str_t name;
    core_str_t email;
} people_ask_texts;

static const char *const people_ask_list_names[] = {"include_removed"};
static const char *const people_ask_add_names[] = {"name", "email"};
static const char *const people_ask_update_names[] = {"person", "name", "email"};
static const char *const people_ask_remove_names[] = {"person"};

static const args_keys people_ask_list_keys = {.names = people_ask_list_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                               .before = "unknown argument; the argument is include_removed",
                                               .after = ""};

static const args_keys people_ask_add_keys = {.names = people_ask_add_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                              .before = "unknown argument; the arguments are name and email",
                                              .after = ""};

static const args_keys people_ask_update_keys = {.names = people_ask_update_names, .count = 3, .echo = ARGS_ECHO_NONE,
                                                 .before = "unknown argument; the arguments are person, name and email",
                                                 .after = ""};

static const args_keys people_ask_remove_keys = {.names = people_ask_remove_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                                 .before = "unknown argument; the argument is person", .after = ""};

static const args_field people_ask_include_removed_field = {.name = "include_removed", .missing = NULL,
                                                            .wrong = "include_removed must be true or false",
                                                            .bad = NULL, .low = 0, .high = 0};

static const args_field people_ask_person_field = {.name = "person", .missing = "person is required",
                                                   .wrong = "person must be an integer from 1 to 4294967295",
                                                   .bad = NULL, .low = 1, .high = UINT32_MAX};

static const args_field people_ask_name_required = {.name = "name", .missing = "name is required",
                                                    .wrong = "name must be a string",
                                                    .bad = "name must be valid UTF-8 without control characters",
                                                    .low = 1, .high = PEOPLE_NAME_MAX};

static const args_field people_ask_name_optional = {.name = "name", .missing = NULL, .wrong = "name must be a string",
                                                    .bad = "name must be valid UTF-8 without control characters",
                                                    .low = 1, .high = PEOPLE_NAME_MAX};

static const args_field people_ask_email_field = {
    .name = "email", .missing = NULL, .wrong = "email must be a string",
    .bad = "email must look like name@example.com: printable ASCII, no spaces, exactly one @", .low = 0,
    .high = PEOPLE_EMAIL_MAX};

static void people_ask_put_texts(unsigned char *tail, const people_ask_texts *texts) {
    if (texts->name.len > 0u) memcpy(tail, texts->name.ptr, texts->name.len);
    if (texts->email.len > 0u) memcpy(tail + texts->name.len, texts->email.ptr, texts->email.len);
}

void people_ask_list(const call_request *call, args_reader *reader, ev_out *out) {
    bool include_removed = false;
    people_answered answered = {.call = *call, .outcome = PEOPLE_OUTCOME_READ};
    (void)args_known(reader, &people_ask_list_keys);
    (void)args_bool(reader, &people_ask_include_removed_field, &include_removed);
    if (args_failing(reader)) {
        people_ask_refuse(call, reader, out);
        return;
    }
    answered.include_removed = include_removed ? 1 : 0;
    if (people_ask_emit_people_answered(out, &answered, 0) != NULL) ev_commit(out);
}

static void people_ask_send_add(const call_request *call, const people_ask_texts *texts, ev_out *out) {
    people_add request = {.call = *call};
    unsigned char *tail = NULL;
    request.name_bytes = (uint16_t)texts->name.len;
    request.email_bytes = (uint16_t)texts->email.len;
    tail = people_ask_emit_people_add(out, &request, (uint32_t)(texts->name.len + texts->email.len));
    if (tail == NULL) return;
    people_ask_put_texts(tail, texts);
    ev_commit(out);
}

void people_ask_add(const call_request *call, args_reader *reader, ev_out *out) {
    people_ask_texts texts = {.name = {NULL, 0}, .email = {NULL, 0}};
    (void)args_known(reader, &people_ask_add_keys);
    (void)argtext_person_name(reader, &people_ask_name_required, &texts.name);
    (void)argtext_person_email(reader, &people_ask_email_field, &texts.email);
    if (args_failing(reader)) {
        people_ask_refuse(call, reader, out);
        return;
    }
    people_ask_send_add(call, &texts, out);
}

static void people_ask_send_update(people_update *request, const people_ask_texts *texts, ev_out *out) {
    unsigned char *tail = NULL;
    request->name_bytes = (uint16_t)texts->name.len;
    request->email_bytes = (uint16_t)texts->email.len;
    tail = people_ask_emit_people_update(out, request, (uint32_t)(texts->name.len + texts->email.len));
    if (tail == NULL) return;
    people_ask_put_texts(tail, texts);
    ev_commit(out);
}

void people_ask_update(const call_request *call, args_reader *reader, ev_out *out) {
    uint64_t person = 0;
    people_ask_texts texts = {.name = {NULL, 0}, .email = {NULL, 0}};
    people_update request = {.call = *call};
    args_rc named = ARGS_FAILED;
    args_rc mailed = ARGS_FAILED;
    (void)args_known(reader, &people_ask_update_keys);
    (void)args_u64(reader, &people_ask_person_field, &person);
    named = argtext_person_name(reader, &people_ask_name_optional, &texts.name);
    mailed = argtext_person_email(reader, &people_ask_email_field, &texts.email);
    if (named == ARGS_ABSENT && mailed == ARGS_ABSENT) args_fail(reader, "give name, email or both");
    if (args_failing(reader)) {
        people_ask_refuse(call, reader, out);
        return;
    }
    request.person = (uint32_t)person;
    request.name_given = named == ARGS_GIVEN ? 1 : 0;
    request.email_given = mailed == ARGS_GIVEN ? 1 : 0;
    people_ask_send_update(&request, &texts, out);
}

void people_ask_remove(const call_request *call, args_reader *reader, ev_out *out) {
    uint64_t person = 0;
    people_remove request = {.call = *call};
    (void)args_known(reader, &people_ask_remove_keys);
    (void)args_u64(reader, &people_ask_person_field, &person);
    if (args_failing(reader)) {
        people_ask_refuse(call, reader, out);
        return;
    }
    request.person = (uint32_t)person;
    (void)people_ask_emit_people_remove(out, &request);
}
