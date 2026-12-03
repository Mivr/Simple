#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"

enum { ADA = 11, BEN = 22, HEAD_BYTES = CALLER_KNOWN_BYTES, KNOWN_ROW = 0, GONE_ROW = 1 };

static const char ada_email[] = "ada@club.example";

static void letters(char *email, uint32_t bytes) {
    memset(email, 'x', bytes);
    memcpy(email + bytes - 13u, "@club.example", 13);
}

static bool preset_with(const caller_emails *image) {
    return evtest_kit_preset(caller_bench_kit(), "caller.emails", image, sizeof *image) == EVTEST_OK;
}

static void t_person_zero_is_never_admitted(ctest_t *test) {
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(0, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 1);
    CHECK_EQ_U64(test, caller_bench_find_text(ada_email), CALLER_BENCH_NOBODY);
}

static void t_the_extreme_person_numbers_are_held_as_given(ctest_t *test) {
    static const uint32_t persons[] = {1, 2, INT32_MAX, (uint32_t)INT32_MAX + 1u, UINT32_MAX - 1u, UINT32_MAX};
    char email[32];
    CHECK(test, caller_bench_open());
    for (size_t index = 0; index < sizeof persons / sizeof persons[0]; index++) {
        (void)snprintf(email, sizeof email, "p%zu@club.example", index);
        CHECK_EQ_I64(test, caller_bench_known(persons[index], email), EVTEST_OK);
        CHECK_EQ_U64(test, caller_bench_find_text(email), persons[index]);
    }
    CHECK_EQ_U64(test, caller_bench_emails()->count, 6);
    CHECK_EQ_I64(test, caller_bench_gone(UINT32_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_gone((uint32_t)INT32_MAX + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 4);
}

static void t_an_email_of_64_bytes_is_held_whole(ctest_t *test) {
    char email[CALLER_ENTRY_EMAIL_MAX];
    letters(email, sizeof email);
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known_bytes(ADA, email, sizeof email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_bytes(email, sizeof email), ADA);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].email_bytes, CALLER_ENTRY_EMAIL_MAX);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 0);
}

static void t_an_email_past_64_bytes_is_ignored_and_counted(ctest_t *test) {
    static const uint32_t lengths[] = {65, 66, 100, 253, CALLER_EMAIL_MAX};
    char email[CALLER_EMAIL_MAX];
    CHECK(test, caller_bench_open());
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        letters(email, lengths[index]);
        CHECK_EQ_I64(test, caller_bench_known_bytes(ADA, email, lengths[index]), EVTEST_OK);
        CHECK_EQ_U64(test, caller_bench_find_bytes(email, lengths[index]), CALLER_BENCH_NOBODY);
    }
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 5);
}

static void t_a_long_email_for_a_held_person_keeps_the_old_entry(ctest_t *test) {
    char email[100];
    letters(email, sizeof email);
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known(ADA, ada_email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known_bytes(ADA, email, sizeof email), EVTEST_OK);
    CHECK(test, caller_bench_holds(ADA, ada_email));
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
}

static void t_a_record_past_the_catalog_range_is_refused_by_the_layout_or_the_values(ctest_t *test) {
    char email[CALLER_EMAIL_MAX + 1];
    static caller_bench_record record;
    letters(email, sizeof email);
    caller_bench_known_record(&record, ADA, email, sizeof email);
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_fold(CALLER_BENCH_KNOWN, &record, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, caller_bench_fold(CALLER_BENCH_KNOWN, &record, true), EVTEST_INVALID);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 0);
}

static void t_a_length_past_the_tail_changes_nothing_but_the_counter(ctest_t *test) {
    static caller_bench_record record;
    caller_bench_known_record(&record, ADA, ada_email, sizeof ada_email - 1u);
    CHECK(test, caller_bench_open());
    caller_bench_fold_directly(KNOWN_ROW, &record, HEAD_BYTES);
    caller_bench_fold_directly(KNOWN_ROW, &record, HEAD_BYTES + sizeof ada_email - 2u);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 2);
    caller_bench_fold_directly(KNOWN_ROW, &record, HEAD_BYTES + sizeof ada_email - 1u);
    CHECK(test, caller_bench_holds(ADA, ada_email));
}

static void t_a_declared_length_of_65535_changes_nothing_but_the_counter(ctest_t *test) {
    static caller_bench_record record;
    caller_bench_known_record(&record, ADA, ada_email, 65535);
    CHECK(test, caller_bench_open());
    caller_bench_fold_directly(KNOWN_ROW, &record, HEAD_BYTES);
    caller_bench_fold_directly(KNOWN_ROW, &record, HEAD_BYTES + CALLER_EMAIL_MAX);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 2);
    CHECK(test, caller_bench_guards_hold());
}

static void t_a_directly_folded_gone_and_known_obey_the_same_rules(ctest_t *test) {
    static caller_bench_record known;
    static caller_bench_record gone;
    caller_bench_known_record(&known, ADA, ada_email, sizeof ada_email - 1u);
    caller_bench_gone_record(&gone, ADA);
    CHECK(test, caller_bench_open());
    caller_bench_fold_directly(KNOWN_ROW, &known, known.length);
    CHECK(test, caller_bench_holds(ADA, ada_email));
    caller_bench_fold_directly(GONE_ROW, &gone, gone.length);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 0);
    CHECK_EQ_U64(test, caller_bench_find_text(ada_email), CALLER_BENCH_NOBODY);
}

static caller_emails *filled_image(void) {
    static caller_emails image;
    memset(&image, 0, sizeof image);
    for (uint32_t index = 0; index < CALLER_EMAILS_CAP; index++) {
        image.entries[index].person = index + 1u;
        image.entries[index].email_bytes = 4;
        memcpy(image.entries[index].email, "a@b", 3);
        image.entries[index].email[3] = (char)index;
    }
    image.count = CALLER_EMAILS_CAP;
    return &image;
}

static void t_a_count_past_the_capacity_in_the_state_is_read_as_the_capacity(ctest_t *test) {
    caller_emails *image = filled_image();
    image->count = UINT32_MAX;
    CHECK(test, caller_bench_open());
    CHECK(test, preset_with(image));
    CHECK_EQ_I64(test, caller_bench_known(5000, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->full, 1);
    CHECK_EQ_I64(test, caller_bench_known(3, ada_email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_find_text(ada_email), 3);
    CHECK_EQ_I64(test, caller_bench_gone(256), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, CALLER_EMAILS_CAP - 1u);
    CHECK_EQ_I64(test, caller_bench_gone(5000), EVTEST_OK);
    CHECK(test, caller_bench_guards_hold());
}

static void t_an_entry_length_past_64_in_the_state_is_read_as_64(ctest_t *test) {
    static caller_emails image;
    char email[CALLER_ENTRY_EMAIL_MAX];
    letters(email, sizeof email);
    memset(&image, 0, sizeof image);
    image.count = 1;
    image.entries[0].person = BEN;
    image.entries[0].email_bytes = UINT16_MAX;
    memcpy(image.entries[0].email, email, sizeof email);
    CHECK(test, caller_bench_open());
    CHECK(test, preset_with(&image));
    CHECK_EQ_I64(test, caller_bench_known_bytes(ADA, email, sizeof email), EVTEST_OK);
    CHECK_EQ_U64(test, caller_bench_emails()->count, 1);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].person, ADA);
    CHECK_EQ_U64(test, caller_bench_emails()->entries[0].email_bytes, CALLER_ENTRY_EMAIL_MAX);
}

static void t_stored_extreme_records_refold_to_the_same_state(ctest_t *test) {
    static caller_emails before;
    char email[CALLER_ENTRY_EMAIL_MAX];
    letters(email, sizeof email);
    CHECK(test, caller_bench_open());
    CHECK_EQ_I64(test, caller_bench_known_bytes(UINT32_MAX, email, sizeof email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known_bytes(0, email, sizeof email), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known_bytes(INT32_MAX, "", 0), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_gone(UINT32_MAX), EVTEST_OK);
    CHECK_EQ_I64(test, caller_bench_known(1, ada_email), EVTEST_OK);
    before = *caller_bench_emails();
    CHECK_EQ_I64(test, evtest_kit_refold(caller_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(&before, caller_bench_emails(), sizeof before) == 0);
    CHECK_EQ_U64(test, caller_bench_emails()->ignored, 2);
}

CTEST_SUITE("caller_range",
            {"person_zero_is_never_admitted", t_person_zero_is_never_admitted},
            {"the_extreme_person_numbers_are_held_as_given", t_the_extreme_person_numbers_are_held_as_given},
            {"an_email_of_64_bytes_is_held_whole", t_an_email_of_64_bytes_is_held_whole},
            {"an_email_past_64_bytes_is_ignored_and_counted", t_an_email_past_64_bytes_is_ignored_and_counted},
            {"a_long_email_for_a_held_person_keeps_the_old_entry",
             t_a_long_email_for_a_held_person_keeps_the_old_entry},
            {"a_record_past_the_catalog_range_is_not_folded",
             t_a_record_past_the_catalog_range_is_refused_by_the_layout_or_the_values},
            {"a_length_past_the_tail_changes_nothing_but_the_counter",
             t_a_length_past_the_tail_changes_nothing_but_the_counter},
            {"a_declared_length_of_65535_changes_nothing_but_the_counter",
             t_a_declared_length_of_65535_changes_nothing_but_the_counter},
            {"a_directly_folded_gone_and_known_obey_the_same_rules",
             t_a_directly_folded_gone_and_known_obey_the_same_rules},
            {"a_count_past_the_capacity_in_the_state_is_read_as_the_cap",
             t_a_count_past_the_capacity_in_the_state_is_read_as_the_capacity},
            {"an_entry_length_past_64_in_the_state_is_read_as_64",
             t_an_entry_length_past_64_in_the_state_is_read_as_64},
            {"stored_extreme_records_refold_to_the_same_state", t_stored_extreme_records_refold_to_the_same_state})
