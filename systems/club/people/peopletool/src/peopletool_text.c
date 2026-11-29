#include "systems/club/people/peopletool/src/peopletool_impl.h"

void peopletool_put(core_buf_t *text, const char *literal) {
    core_buf_put_str(text, core_str_from_cstr(literal));
}

void peopletool_put_unrecorded(const peopletool_call_t *call) {
    peopletool_put(call->text, "the change could not be recorded");
    *call->is_error = true;
}

void peopletool_put_person(const peopletool_call_t *call, uint32_t person) {
    core_buf_t *text = call->text;
    core_str_t email = people_email(call->slice, person);
    if (!people_exists(call->slice, person)) return;
    peopletool_put(text, "person ");
    core_buf_put_u64(text, person);
    peopletool_put(text, ": ");
    core_buf_put_str(text, people_name(call->slice, person));
    if (email.len > 0) {
        peopletool_put(text, "; email ");
        core_buf_put_str(text, email);
    } else {
        peopletool_put(text, "; no email");
    }
    peopletool_put(text, people_active(call->slice, person) ? "; active\n" : "; removed\n");
}

static void put_full(core_buf_t *text) {
    peopletool_put(text, "Refused: the list of people is full (");
    core_buf_put_u64(text, PEOPLE_CAP);
    peopletool_put(text, " people, removed ones included).\n");
}

static void put_email_taken(const peopletool_call_t *call, const people_rejected_t *rejected, core_str_t email) {
    peopletool_put(call->text, "Refused: the email ");
    core_buf_put_str(call->text, email);
    peopletool_put(call->text, " already belongs to person ");
    core_buf_put_u64(call->text, rejected->holder);
    peopletool_put(call->text, ".\n");
    peopletool_put_person(call, rejected->holder);
}

static void put_no_person(core_buf_t *text, uint32_t person) {
    peopletool_put(text, "Refused: there is no person ");
    core_buf_put_u64(text, person);
    peopletool_put(text, ".\n");
}

static void put_removed(const peopletool_call_t *call, uint32_t person) {
    peopletool_put(call->text, "Refused: person ");
    core_buf_put_u64(call->text, person);
    peopletool_put(call->text, " is removed and cannot be changed.\n");
    peopletool_put_person(call, person);
}

static const char *plain_refusal(uint8_t reason) {
    if (reason == PEOPLE_REJECT_BAD_NAME) return "Refused: the name is not valid.\n";
    if (reason == PEOPLE_REJECT_BAD_EMAIL) return "Refused: the email is not valid.\n";
    return "Refused: the change was not understood.\n";
}

void peopletool_put_refusal(const peopletool_call_t *call, const people_rejected_t *rejected, core_str_t email) {
    *call->is_error = true;
    if (rejected->reason == PEOPLE_REJECT_FULL) {
        put_full(call->text);
    } else if (rejected->reason == PEOPLE_REJECT_EMAIL_TAKEN) {
        put_email_taken(call, rejected, email);
    } else if (rejected->reason == PEOPLE_REJECT_NO_PERSON) {
        put_no_person(call->text, rejected->person);
    } else if (rejected->reason == PEOPLE_REJECT_REMOVED) {
        put_removed(call, rejected->person);
    } else {
        peopletool_put(call->text, plain_refusal(rejected->reason));
    }
}

static uint32_t count_active(const people_slice_t *slice) {
    uint32_t id, active = 0;
    for (id = 1; id <= people_count(slice); id++) {
        if (people_active(slice, id)) active++;
    }
    return active;
}

static void put_list_head(core_buf_t *text, const people_slice_t *slice, bool include_removed) {
    uint32_t all = people_count(slice);
    uint32_t active = count_active(slice);
    if (!include_removed) {
        peopletool_put(text, "Active people: ");
        core_buf_put_u64(text, active);
        peopletool_put(text, ".\n");
        return;
    }
    peopletool_put(text, "People: ");
    core_buf_put_u64(text, all);
    peopletool_put(text, " (");
    core_buf_put_u64(text, active);
    peopletool_put(text, " active, ");
    core_buf_put_u64(text, all - active);
    peopletool_put(text, " removed).\n");
}

void peopletool_put_list(const peopletool_call_t *call, bool include_removed) {
    uint32_t id;
    put_list_head(call->text, call->slice, include_removed);
    for (id = 1; id <= people_count(call->slice); id++) {
        if (include_removed || people_active(call->slice, id)) peopletool_put_person(call, id);
    }
}
