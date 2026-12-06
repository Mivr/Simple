#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/tests/caller_bench.h"
#include "lib/mod/caller/tests/caller_model.h"

enum { SMALL_PERSONS = 8, SMALL_SPELLINGS = 12, WIDE_PERSONS = 700, WIDE_EMAILS = 800, START_ONE_IN = 150, GONE_ONE_IN = 8 };

typedef struct run {
    uint32_t state;
    uint32_t starts;
    uint32_t persons;
    uint32_t emails;
    bool small;
} run;

static caller_model model;

static uint32_t next_random(run *scene) {
    scene->state ^= scene->state << 13;
    scene->state ^= scene->state >> 17;
    scene->state ^= scene->state << 5;
    return scene->state;
}

static uint32_t spelling_of(char *email, size_t bytes, uint32_t index, bool small) {
    static const char *const names[] = {"ada", "BEN", "cal", "Dee", "eve", "FAY"};
    if (small) {
        int written = snprintf(email, bytes, "%s@%s.example", names[index % 6u], index < 6u ? "club" : "CLUB");
        return (uint32_t)written;
    }
    return (uint32_t)snprintf(email, bytes, "%c%u@club.example", index % 2u == 0u ? 'p' : 'P', (unsigned)(index / 2u));
}

static bool apply_known(run *scene) {
    char email[48];
    uint32_t person = 1u + next_random(scene) % scene->persons;
    uint32_t bytes = spelling_of(email, sizeof email, next_random(scene) % scene->emails, scene->small);
    caller_model_known_plain(&model, person, (const unsigned char *)email, bytes);
    return caller_bench_known_bytes(person, email, bytes) == EVTEST_OK;
}

static bool apply_gone(run *scene) {
    uint32_t person = 1u + next_random(scene) % (scene->persons + 2u);
    caller_model_gone(&model, person);
    return caller_bench_gone(person) == EVTEST_OK;
}

static bool apply_start(run *scene) {
    caller_model_start(&model);
    scene->starts++;
    return caller_bench_start(scene->starts) == EVTEST_OK;
}

static bool apply_one(run *scene) {
    uint32_t pick = next_random(scene) % START_ONE_IN;
    if (pick == 0u && scene->small) return apply_start(scene);
    return pick % GONE_ONE_IN == 1u ? apply_gone(scene) : apply_known(scene);
}

static bool one_run(run *scene, uint32_t operations) {
    caller_model_start(&model);
    if (!caller_bench_open()) return false;
    for (uint32_t index = 0; index < operations; index++) {
        if (!apply_one(scene)) return false;
        if (!caller_model_matches(&model, caller_bench_emails())) return false;
    }
    return caller_bench_guards_hold();
}

static void t_small_domain_sequences_equal_the_model(ctest_t *test) {
    for (uint32_t seed = 1; seed <= 20; seed++) {
        run scene = {.state = seed * 2654435761u, .starts = 1, .persons = SMALL_PERSONS,
                     .emails = SMALL_SPELLINGS, .small = true};
        CHECK(test, one_run(&scene, 300));
    }
}

static void t_wide_domain_sequences_equal_the_model_through_the_capacity(ctest_t *test) {
    unsigned full_runs = 0;
    for (uint32_t seed = 1; seed <= 4; seed++) {
        run scene = {.state = seed * 40503u + 7u, .starts = 1, .persons = WIDE_PERSONS, .emails = WIDE_EMAILS};
        CHECK(test, one_run(&scene, 2500));
        if (model.full > 0u) full_runs++;
    }
    CHECK(test, full_runs > 0u);
}

static void t_the_model_replaces_the_person_and_the_email(ctest_t *test) {
    unsigned char first[] = "ada@club.example";
    unsigned char second[] = "ADA@CLUB.EXAMPLE";
    caller_model_start(&model);
    caller_model_known_plain(&model, 1, first, 16);
    caller_model_known_plain(&model, 2, second, 16);
    CHECK_EQ_U64(test, model.count, 1);
    CHECK_EQ_U64(test, caller_model_find(&model, first, 16), 2);
    caller_model_known_plain(&model, 2, (const unsigned char *)"x@y.example", 11);
    CHECK_EQ_U64(test, caller_model_find(&model, first, 16), 0);
    caller_model_gone(&model, 2);
    CHECK_EQ_U64(test, model.count, 0);
}

static void t_the_model_refuses_what_the_directory_refuses(ctest_t *test) {
    unsigned char email[CALLER_EMAIL_MAX];
    memset(email, 'x', sizeof email);
    caller_model_fact short_tail = {.person = 1, .declared = 10, .available = 9, .email = email};
    caller_model_start(&model);
    caller_model_known_plain(&model, 0, email, 10);
    caller_model_known_plain(&model, 1, email, 0);
    caller_model_known_plain(&model, 1, email, 65);
    caller_model_known(&model, &short_tail);
    CHECK_EQ_U64(test, model.count, 0);
    CHECK_EQ_U64(test, model.ignored, 4);
    CHECK_EQ_U64(test, model.full, 0);
}

CTEST_SUITE("caller_model",
            {"small_domain_sequences_equal_the_model", t_small_domain_sequences_equal_the_model},
            {"wide_domain_sequences_equal_the_model_through_the_cap",
             t_wide_domain_sequences_equal_the_model_through_the_capacity},
            {"the_model_replaces_the_person_and_the_email", t_the_model_replaces_the_person_and_the_email},
            {"the_model_refuses_what_the_directory_refuses", t_the_model_refuses_what_the_directory_refuses})
