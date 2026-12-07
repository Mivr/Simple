#include <stdio.h>

#include "ctest/ctest.h"
#include "tools/parity/cases/people/people_bundle.h"
#include "tools/parity/cases/people/people_coverage.h"
#include "tools/parity/cases/people/people_goldens.h"

typedef struct expectation {
    const char *group;
    const char *case_id;
    const char *needle;
} expectation;

static const expectation identity_texts[] = {
    {"identity", "identity-refusals", "Refused: no signed-in caller. This server answers tool calls only for requests that pass its sign-in proxy."},
    {"identity", "identity-refusals", "Refused: the sign-in carries no usable email address."},
    {"identity", "identity-refusals", "http 431"},
    {"identity", "identity-refusals", "http 403"},
    {"identity", "identity-callers", "Refused: the sign-in email cannot be used here."},
    {"identity", "identity-callers", "person 2: caller02; email caller02@example.org; active"},
    {"identity", "identity-tokens", "Refused: the sign-in has expired or is not valid yet."},
    {"identity", "identity-tokens", "Refused: this service token is not allowed here."},
    {"identity", "identity-tokens", "Refused: the server cannot check sign-ins right now."},
    {"identity", "identity-reader", "Refused: this sign-in email is reserved for a service."},
    {"identity", "identity-reader", "person 1: Invoice reader; email invoice-reader@service.invalid; active"},
    {"identity", "identity-full", "because it is full"},
    {"identity", "identity-tools-list", "{\"name\":\"people\",\"title\":\"People\""},
};

static const expectation conformance_texts[] = {
    {"conformance", "people-conformance", "Added.\\nperson #: Conformance Person; email conf-p@example.com; active\\n"},
    {"conformance", "people-conformance", "Added.\\nperson #: Иван 17; email cyr-17@example.com; active\\n"},
    {"conformance", "people-conformance", "Refused: the email conf-p@example.com already belongs to person #."},
    {"conformance", "people-conformance", "email must look like name@example.com"},
    {"conformance", "people-conformance", "name is required"},
    {"conformance", "people-conformance", "Updated.\\nperson #: Conformance Person Renamed; email conf-p@example.com; active"},
    {"conformance", "people-conformance", "No change.\\n"},
    {"conformance", "people-conformance", "give name, email or both"},
    {"conformance", "people-conformance", "Refused: there is no person 4000000000."},
    {"conformance", "people-conformance", "Removed.\\nperson #: Conformance Person Renamed; email conf-p@example.com; removed"},
    {"conformance", "people-conformance", "Already removed.\\n"},
    {"conformance", "people-conformance", "is removed and cannot be changed."},
    {"conformance", "people-conformance", "People: # (# active, # removed)."},
    {"conformance", "people-conformance", "include_removed must be true or false"},
};

static bool in_transcript(const expectation *row) {
    core_str_t bundle;
    people_block block;
    core_str_t wanted = core_str_from_cstr(row->case_id);
    if (!people_golden_of(row->group, &bundle) || !people_bundle_find(bundle, wanted, &block)) {
        return false;
    }
    return people_coverage_has(block.transcript, core_str_from_cstr(row->needle));
}

static void check_rows(ctest_t *test, const expectation *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!in_transcript(&rows[index])) {
            fprintf(stderr, "missing in %s: %s\n", rows[index].case_id, rows[index].needle);
        }
        CHECK(test, in_transcript(&rows[index]));
    }
}

static void t_identity_replies_are_the_conformance_texts(ctest_t *test) {
    check_rows(test, identity_texts, sizeof identity_texts / sizeof identity_texts[0]);
}

static void t_people_replies_are_the_conformance_texts(ctest_t *test) {
    check_rows(test, conformance_texts, sizeof conformance_texts / sizeof conformance_texts[0]);
}

CTEST_SUITE("people_golden",
            {"identity_replies_are_the_conformance_texts", t_identity_replies_are_the_conformance_texts},
            {"people_replies_are_the_conformance_texts", t_people_replies_are_the_conformance_texts})
