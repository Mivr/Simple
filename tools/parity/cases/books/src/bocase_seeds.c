#include "tools/dump/new/golden/seed_log.h"
#include "tools/parity/cases/books/base_empty.h"
#include "tools/parity/cases/books/base_full.h"
#include "tools/parity/cases/books/base_story.h"
#include "tools/parity/cases/books/base_typical.h"
#include "tools/parity/cases/books/seed_story.h"
#include "tools/parity/cases/books/bocase_cases.h"

enum { LOG_HEADER_BYTES = 32, LOG_RECORD_BYTES = 104 };

const char *const bocase_seed_names[4] = {"empty", "typical", "full", "story"};

static core_str_t bytes_of(const unsigned char *bytes, size_t length) {
    return (core_str_t){(const char *)bytes, length};
}

bool bocase_seed_log(bocase_seed seed, core_str_t *log) {
    switch (seed) {
    case BOCASE_TYPICAL: *log = bytes_of(golden_seed_log, LOG_HEADER_BYTES + LOG_RECORD_BYTES * BOCASE_SEED_RECORDS); return true;
    case BOCASE_FULL: *log = bytes_of(golden_seed_log, golden_seed_log_len); return true;
    case BOCASE_STORY: *log = bytes_of(bocase_seed_story, bocase_seed_story_len); return true;
    default: return false;
    }
}

static const struct {
    const unsigned char *bytes;
    const size_t *length;
} bases[] = {
    {bocase_base_empty, &bocase_base_empty_len},   {bocase_base_typical, &bocase_base_typical_len},
    {bocase_base_full, &bocase_base_full_len},     {bocase_base_story, &bocase_base_story_len},
};

bool bocase_seed_base(bocase_seed seed, core_str_t *dump) {
    if ((int)seed < 0 || (size_t)seed >= sizeof bases / sizeof bases[0]) {
        return false;
    }
    *dump = bytes_of(bases[seed].bytes, *bases[seed].length);
    return true;
}
