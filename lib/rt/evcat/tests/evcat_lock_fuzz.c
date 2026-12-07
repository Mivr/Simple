#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/counts_lock.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/kiosk_desk_lock.h"
#include "lib/rt/evcat/kiosk_foreign_lock.h"
#include "lib/rt/evcat/roll_lock.h"
#include "lib/rt/evcat/runtime_lock.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evdecl/evdecl.h"

enum { TEXT_CAP = 8192, CASES = 5, HEADER_BYTES = 5, MAX_CUT = 64 };

typedef struct lock_case {
    const ev_catalog *catalog;
    const unsigned char *lock;
    size_t len;
} lock_case;

static uint8_t text[TEXT_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static lock_case pick_case(uint8_t choice) {
    lock_case cases[CASES] = {
        {&ev_rt_catalog, runtime_lock, runtime_lock_len},
        {&evcat_counts_catalog, counts_lock, counts_lock_len},
        {&evcat_desk_catalog, kiosk_desk_lock, kiosk_desk_lock_len},
        {&evcat_kiosk_foreign_catalog, kiosk_foreign_lock, kiosk_foreign_lock_len},
        {&evcat_roll_library, roll_lock, roll_lock_len},
    };
    return cases[choice % CASES];
}

static size_t count_lines(const uint8_t *bytes, size_t len) {
    size_t lines = 1;
    for (size_t offset = 0; offset < len; offset++) lines += bytes[offset] == '\n' ? 1 : 0;
    return lines;
}

static void check_text(const lock_case *chosen, const uint8_t *bytes, size_t len) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(chosen->catalog, bytes, len, &report);
    require(result == report.result && (uint32_t)result <= EVCAT_LOCK_STALE && result != EVCAT_LOCK_ARG);
    require(memchr(report.expected, '\0', sizeof report.expected) != NULL);
    require(report.entry == EVCAT_NO_INDEX || report.entry <= chosen->catalog->entry_count);
    if (result == EVCAT_LOCK_OK) {
        require(len == chosen->len && memcmp(bytes, chosen->lock, len) == 0);
        require(report.line == 0 && report.expected[0] == '\0');
        return;
    }
    require(report.line >= 1 && report.line <= count_lines(bytes, len) + 1);
}

static size_t splice(const lock_case *chosen, const uint8_t *data, size_t size) {
    size_t position = ((size_t)data[2] | (size_t)data[3] << 8) % (chosen->len + 1);
    size_t cut = data[4] % MAX_CUT;
    size_t insert = size - HEADER_BYTES;
    size_t rest = 0;
    if (cut > chosen->len - position) cut = chosen->len - position;
    rest = chosen->len - position - cut;
    if (insert > TEXT_CAP - chosen->len) insert = TEXT_CAP - chosen->len;
    memcpy(text, chosen->lock, position);
    memcpy(text + position, data + HEADER_BYTES, insert);
    memcpy(text + position + insert, chosen->lock + position + cut, rest);
    return position + insert + rest;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    lock_case chosen;
    size_t len;
    if (size < HEADER_BYTES) return 0;
    chosen = pick_case(data[0]);
    if (data[1] % 2 == 0) {
        len = size - HEADER_BYTES < TEXT_CAP ? size - HEADER_BYTES : TEXT_CAP;
        memcpy(text + TEXT_CAP - len, data + HEADER_BYTES, len);
        check_text(&chosen, text + TEXT_CAP - len, len);
        return 0;
    }
    len = splice(&chosen, data, size);
    memmove(text + TEXT_CAP - len, text, len);
    check_text(&chosen, text + TEXT_CAP - len, len);
    return 0;
}
