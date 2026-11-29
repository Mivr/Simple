#include "systems/club/people/peopletool/src/peopletool_impl.h"

static const char *const list_keys[] = {"include_removed"};
static const char *const add_keys[] = {"name", "email"};
static const char *const update_keys[] = {"person", "name", "email"};
static const char *const remove_keys[] = {"person"};

static const peopletool_keys_t list_known = {list_keys, 1, "unknown argument; the argument is include_removed"};
static const peopletool_keys_t add_known = {add_keys, 2, "unknown argument; the arguments are name and email"};
static const peopletool_keys_t update_known = {update_keys, 3,
                                               "unknown argument; the arguments are person, name and email"};
static const peopletool_keys_t remove_known = {remove_keys, 1, "unknown argument; the argument is person"};

static peopletool_result_t submit_built(const peopletool_call_t *call, bool built, const ev_t *command) {
    if (!built) return peopletool_not_recorded();
    return peopletool_submit(call, command);
}

static peopletool_result_t rename_person(const peopletool_call_t *call, uint32_t person, core_str_t name) {
    ev_t command;
    return submit_built(call, people_make_rename(&command, person, name), &command);
}

static peopletool_result_t set_email(const peopletool_call_t *call, uint32_t person, core_str_t email) {
    ev_t command;
    return submit_built(call, people_make_set_email(&command, person, email), &command);
}

static peopletool_result_t add_by_email_then_rename(const peopletool_call_t *call, core_str_t name,
                                                    core_str_t email) {
    ev_t command;
    peopletool_result_t added = submit_built(call, people_make_add(&command, email, core_str_from_cstr("")), &command);
    if (added.outcome != PEOPLETOOL_CHANGED || added.added == 0) return added;
    if (rename_person(call, added.added, name).outcome == PEOPLETOOL_NOT_RECORDED) return peopletool_not_recorded();
    return added;
}

static peopletool_result_t submit_add(const peopletool_call_t *call, core_str_t name, core_str_t email) {
    ev_t command;
    if (people_make_add(&command, email, name)) return peopletool_submit(call, &command);
    return add_by_email_then_rename(call, name, email);
}

static void answer_add(const peopletool_call_t *call, const peopletool_result_t *result, core_str_t email) {
    if (result->outcome == PEOPLETOOL_REFUSED) {
        peopletool_put_refusal(call, &result->rejected, email);
    } else if (result->outcome == PEOPLETOOL_CHANGED && result->added != 0) {
        peopletool_put(call->text, "Added.\n");
        peopletool_put_person(call, result->added);
    } else {
        peopletool_put_unrecorded(call);
    }
}

static void answer_change(const peopletool_call_t *call, const peopletool_result_t *result, uint32_t person,
                          core_str_t email) {
    if (result->outcome == PEOPLETOOL_NOT_RECORDED) {
        peopletool_put_unrecorded(call);
        return;
    }
    if (result->outcome == PEOPLETOOL_REFUSED) {
        peopletool_put_refusal(call, &result->rejected, email);
        return;
    }
    peopletool_put(call->text, result->outcome == PEOPLETOOL_CHANGED ? "Updated.\n" : "No change.\n");
    peopletool_put_person(call, person);
}

static peopletool_result_t submit_update(const peopletool_call_t *call, uint32_t person,
                                         const peopletool_value_t *name, const peopletool_value_t *email) {
    peopletool_result_t first = peopletool_unchanged();
    peopletool_result_t second;
    if (email->given) first = set_email(call, person, email->value);
    if (!name->given || first.outcome == PEOPLETOOL_REFUSED || first.outcome == PEOPLETOOL_NOT_RECORDED) return first;
    second = rename_person(call, person, name->value);
    if (second.outcome == PEOPLETOOL_UNCHANGED) second.outcome = first.outcome;
    return second;
}

static void answer_remove(const peopletool_call_t *call, const peopletool_result_t *result, uint32_t person) {
    if (result->outcome == PEOPLETOOL_NOT_RECORDED) {
        peopletool_put_unrecorded(call);
        return;
    }
    if (result->outcome == PEOPLETOOL_REFUSED) {
        peopletool_put_refusal(call, &result->rejected, core_str_from_cstr(""));
        return;
    }
    peopletool_put(call->text, result->outcome == PEOPLETOOL_CHANGED ? "Removed.\n" : "Already removed.\n");
    peopletool_put_person(call, person);
}

bool peopletool_list_people(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    peopletool_call_t call;
    bool include_removed = false;
    if (text == NULL || is_error == NULL) return false;
    if (peopletool_open(&call, ctx, args, &list_known, text, is_error) &&
        peopletool_read_include_removed(&call, args, &include_removed)) {
        peopletool_put_list(&call, include_removed);
    }
    return peopletool_finish(&call);
}

bool peopletool_add_person(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    peopletool_call_t call;
    peopletool_value_t name, email;
    peopletool_result_t result;
    if (text == NULL || is_error == NULL) return false;
    if (peopletool_open(&call, ctx, args, &add_known, text, is_error) &&
        peopletool_read_name(&call, args, true, &name) && peopletool_read_email(&call, args, &email)) {
        result = submit_add(&call, name.value, email.value);
        answer_add(&call, &result, email.value);
    }
    return peopletool_finish(&call);
}

static bool read_update(const peopletool_call_t *call, const json_value_t *args, uint32_t *person,
                        peopletool_value_t *name, peopletool_value_t *email) {
    if (!peopletool_read_person(call, args, person) || !peopletool_read_name(call, args, false, name) ||
        !peopletool_read_email(call, args, email)) {
        return false;
    }
    if (!name->given && !email->given) return peopletool_fail(call, "give name, email or both");
    return true;
}

bool peopletool_update_person(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    peopletool_call_t call;
    peopletool_value_t name, email;
    peopletool_result_t result;
    uint32_t person = 0;
    if (text == NULL || is_error == NULL) return false;
    if (peopletool_open(&call, ctx, args, &update_known, text, is_error) &&
        read_update(&call, args, &person, &name, &email)) {
        result = submit_update(&call, person, &name, &email);
        answer_change(&call, &result, person, email.value);
    }
    return peopletool_finish(&call);
}

bool peopletool_remove_person(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    peopletool_call_t call;
    peopletool_result_t result;
    uint32_t person = 0;
    ev_t command;
    if (text == NULL || is_error == NULL) return false;
    if (peopletool_open(&call, ctx, args, &remove_known, text, is_error) &&
        peopletool_read_person(&call, args, &person)) {
        result = submit_built(&call, people_make_remove(&command, person), &command);
        answer_remove(&call, &result, person);
    }
    return peopletool_finish(&call);
}
