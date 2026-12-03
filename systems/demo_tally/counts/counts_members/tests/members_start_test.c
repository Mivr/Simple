#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

static counts_members_book preset;

static void t_every_member_is_sent_again_after_a_start(ctest_t *test) {
    static counts_members_book before;
    CHECK(test, members_bench_open());
    CHECK(test, members_bench_admit("first@example.test"));
    CHECK(test, members_bench_admit("Second@example.test"));
    CHECK(test, members_bench_admit("third@example.test"));
    before = *members_bench_book_state();
    CHECK_EQ_I64(test, evtest_kit_start(members_bench_kit(), 2, 5000), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&members_bench_kit()->bench), 3);
    CHECK(test, members_bench_is_known(0, 0, 1, "first@example.test"));
    CHECK(test, members_bench_is_known(1, 0, 2, "Second@example.test"));
    CHECK(test, members_bench_is_known(2, 0, 3, "third@example.test"));
    CHECK_EQ_MEM(test, members_bench_book_state(), sizeof before, &before, sizeof before);
}

static void t_a_start_with_no_member_sends_nothing(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, evtest_kit_start(members_bench_kit(), 1, 5000), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&members_bench_kit()->bench), 0);
}

static void t_a_full_book_is_sent_again_whole(ctest_t *test) {
    char email[24];
    CHECK(test, members_bench_open());
    for (uint32_t index = 1; index <= COUNTS_MEMBERS_MAX; index++) {
        (void)snprintf(email, sizeof email, "member%u@example.test", index);
        CHECK(test, members_bench_admit(email));
    }
    CHECK_EQ_I64(test, evtest_kit_start(members_bench_kit(), 3, 5000), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&members_bench_kit()->bench), COUNTS_MEMBERS_MAX);
    CHECK(test, members_bench_is_known(63, 0, 64, "member64@example.test"));
    CHECK_EQ_U64(test, members_bench_book_state()->ignored, 0);
}

static void t_a_start_sends_no_member_the_book_does_not_hold(ctest_t *test) {
    memset(&preset, 0, sizeof preset);
    preset.count = UINT32_MAX;
    preset.members[0] = (counts_member){.person = 1, .email_bytes = 5, .email = "a@b.c"};
    preset.members[1] = (counts_member){.person = 0, .email_bytes = 5, .email = "a@b.d"};
    preset.members[2] = (counts_member){.person = 3, .email_bytes = 65, .email = "a@b.e"};
    preset.members[3] = (counts_member){.person = 4, .email_bytes = 0};
    preset.members[4] = (counts_member){.person = 5, .email_bytes = 5, .email = "a@b.f"};
    CHECK(test, members_bench_open());
    CHECK_EQ_I64(test, evtest_kit_preset(members_bench_kit(), "counts.members", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(members_bench_kit(), 4, 5000), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&members_bench_kit()->bench), 2);
    CHECK(test, members_bench_is_known(0, 0, 1, "a@b.c"));
    CHECK(test, members_bench_is_known(1, 0, 5, "a@b.f"));
}

static void t_the_book_is_never_emptied_by_a_start(ctest_t *test) {
    CHECK(test, members_bench_open());
    CHECK(test, members_bench_admit("first@example.test"));
    CHECK_EQ_I64(test, evtest_kit_start(members_bench_kit(), 2, 5000), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(members_bench_kit(), 3, 6000), EVTEST_OK);
    CHECK_EQ_U64(test, members_bench_book_state()->count, 1);
    CHECK_EQ_I64(test, members_bench_ask("first@example.test"), EVTEST_OK);
    CHECK(test, members_bench_only_known(1, "first@example.test"));
}

CTEST_SUITE("members_start",
            {"every_member_is_sent_again_after_a_start", t_every_member_is_sent_again_after_a_start},
            {"a_start_with_no_member_sends_nothing", t_a_start_with_no_member_sends_nothing},
            {"a_full_book_is_sent_again_whole", t_a_full_book_is_sent_again_whole},
            {"a_start_sends_no_member_the_book_does_not_hold", t_a_start_sends_no_member_the_book_does_not_hold},
            {"the_book_is_never_emptied_by_a_start", t_the_book_is_never_emptied_by_a_start})
