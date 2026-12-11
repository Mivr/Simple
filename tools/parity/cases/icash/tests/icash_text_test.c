#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/case/case.h"
#include "tools/parity/cases/icash/iccase.h"

enum { ROOM = 4096 };

static char room[ROOM];
static char why_room[512];
static case_file file;

static void t_exchanges_lose_their_step_and_their_clock(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    iccase_put_exchanges(&out, core_str_from_cstr("7 icash login 200 POST /clientapi/v1/login api_key=k&nonce=12&"
                                                  "signature=AB\n9 icash get-sale-items 0 POST /x ses=S\n"));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "exchange icash login 200 POST /clientapi/v1/login api_key=k&nonce=*&"
                                            "signature=*\nexchange icash get-sale-items 0 POST /x ses=S\n");
}

static void t_a_bundle_splits_into_what_was_put(ctest_t *test) {
    iccase_block block = {core_str_from_cstr("case c\n1 0 a\n"), core_str_from_cstr("people 1\nexchange x\n")};
    iccase_block back;
    core_buf_t out;
    CHECK(test, core_buf_init(&out, room, sizeof room));
    CHECK(test, iccase_bundle_put(&out, &block));
    CHECK(test, iccase_bundle_split(core_buf_str(&out), &back));
    CHECK(test, core_str_eq(back.transcript, block.transcript));
    CHECK(test, core_str_eq(back.dump, block.dump));
    CHECK(test, !iccase_bundle_split(core_str_from_cstr("case c\n1 0 a\n"), &back));
    CHECK(test, !iccase_bundle_split(core_str_from_cstr("x== dump\n"), &back));
}

static void check_bodies(ctest_t *test) {
    core_buf_t body;
    for (uint32_t step = 0; step < file.step_count; step++) {
        if (file.step[step].kind != CASE_ANSWER) continue;
        CHECK(test, core_buf_init(&body, room, sizeof room));
        CHECK(test, iccase_body(NULL, case_text(&file, file.step[step].answer.body), &body));
    }
}

static void t_every_case_reads_and_every_body_it_names_is_there(ctest_t *test) {
    core_buf_t why;
    core_buf_t body;
    for (size_t index = 0; index < iccase_case_count; index++) {
        CHECK(test, core_buf_init(&why, why_room, sizeof why_room));
        CHECK_EQ_I64(test, case_read(&file, iccase_text(&iccase_cases[index]), &why), CASE_OK);
        CHECK(test, iccase_case_named(iccase_cases[index].name) == &iccase_cases[index]);
        check_bodies(test);
    }
    CHECK(test, iccase_case_named("no-such-case") == NULL);
    CHECK(test, !iccase_body(NULL, core_str_from_cstr("bodies/none.json"), &body));
    CHECK(test, iccase_venue().len > 0);
}

CTEST_SUITE("icash_text", {"exchanges_lose_their_step_and_their_clock", t_exchanges_lose_their_step_and_their_clock},
            {"a_bundle_splits_into_what_was_put", t_a_bundle_splits_into_what_was_put},
            {"every_case_reads_and_every_body_it_names_is_there",
             t_every_case_reads_and_every_body_it_names_is_there})
