#include "lib/base/core/buf.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "systems/club/people/people/people.h"
#include "systems/club/root/app/src/internal.h"

static const char k_token_header[] = "Cf-Access-Jwt-Assertion";
static const char k_email_claim[] = "email";
static const char k_no_caller[] =
    "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy.";
static const char k_no_people[] = "Refused: this server has no people list.";
static const char k_bad_email[] = "Refused: the sign-in email cannot be used here.";
static const char k_list_full[] = "Refused: the caller could not be added to the people list, because it is full.";
static const char k_not_added[] = "Refused: the caller could not be added to the people list.";

void app_read_caller(app_t *a) {
    core_str_t token = httpsrv_header(&a->req_, (core_str_t){k_token_header, sizeof k_token_header - 1u});
    core_str_t claim = {k_email_claim, sizeof k_email_claim - 1u};
    size_t len = 0;
    a->has_email_ = false;
    a->n_email_ = 0;
    if (token.ptr == NULL) {
        return;
    }
    if (claims_string(token, CLAIMS_PAYLOAD, claim, a->claims_, sizeof a->claims_, a->email_, sizeof a->email_,
                      &len) == CLAIMS_OK) {
        a->has_email_ = true;
        a->n_email_ = len;
    }
}

static core_str_t local_part(core_str_t email) {
    for (size_t i = email.len; i > 0; i--) {
        if (email.ptr[i - 1u] == '@') {
            return (core_str_t){email.ptr, i - 1u};
        }
    }
    return email;
}

static const char *add_caller(app_t *a, const people_slice_t *people, core_str_t email) {
    hub_out_t out = app_plain_out(a);
    ev_t command;
    if (!people_email_ok(email)) {
        return k_bad_email;
    }
    if (people_count(people) >= PEOPLE_CAP) {
        return k_list_full;
    }
    if (!people_make_add(&command, email, local_part(email))) {
        return k_bad_email;
    }
    app_count_run(a, hub_run(&a->hub_, &command, &out, NULL));
    return NULL;
}

static const char *find_caller(app_t *a, uint32_t *person) {
    const people_slice_t *people = hub_slice(&a->hub_, CLUB_SLICE_PEOPLE);
    core_str_t email = {a->email_, a->n_email_};
    const char *refusal;
    if (!a->has_email_) {
        return k_no_caller;
    }
    if (people == NULL) {
        return k_no_people;
    }
    *person = people_by_email(people, email);
    if (*person != 0) {
        return NULL;
    }
    refusal = add_caller(a, people, email);
    if (refusal != NULL) {
        return refusal;
    }
    *person = people_by_email(people, email);
    return *person == 0 || a->dead_ ? k_not_added : NULL;
}

bool app_admit(void *ctx, size_t toolset, size_t tool, core_buf_t *text) {
    app_t *a = ctx;
    uint32_t person = 0;
    const char *refusal = find_caller(a, &person);
    if (refusal != NULL) {
        core_buf_put_str(text, core_str_from_cstr(refusal));
        return false;
    }
    a->call_ = (club_call_t){person, a->now_utc_};
    a->toolset_ = (uint16_t)toolset;
    a->tool_ = (uint16_t)tool;
    a->in_call_ = true;
    a->written_ = false;
    return true;
}
