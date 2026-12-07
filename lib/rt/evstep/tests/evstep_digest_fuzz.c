#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/rawfile/rawfile.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { LONGEST = 512, ROOM = LONGEST + 8, HEAD_BYTES = 5, OP_BYTES = 4, MOST_OPS = 16, WORD = 8, OP_KINDS = 7 };

typedef struct fuzz_case {
    _Alignas(8) unsigned char before[ROOM];
    _Alignas(8) unsigned char after[ROOM];
    _Alignas(8) unsigned char masked_before[ROOM];
    _Alignas(8) unsigned char masked_after[ROOM];
    uint32_t shift;
    uint32_t count;
    uint32_t split;
    uint32_t owned_bytes;
    uint64_t first_word;
    uint64_t stream;
} fuzz_case;

typedef struct fuzz_op {
    uint8_t kind;
    uint8_t first;
    uint8_t second;
    uint8_t value;
} fuzz_op;

static fuzz_case fuzz;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(void) {
    uint64_t value;
    fuzz.stream += 0x9E3779B97F4A7C15u;
    value = fuzz.stream;
    value =(value ^ (value >> 30)) * 0xBF58476D1CE4E5B9u;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBu;
    return value ^ (value >> 31);
}

static unsigned char *word_place(unsigned char *bytes, uint8_t index) {
    return bytes + fuzz.shift + (uint32_t)(index % (fuzz.count / WORD)) * WORD;
}

static uint64_t word_at(unsigned char *bytes, uint8_t index) {
    uint64_t word;
    memcpy(&word, word_place(bytes, index), sizeof word);
    return word;
}

static void put_word(unsigned char *bytes, uint8_t index, uint64_t word) {
    memcpy(word_place(bytes, index), &word, sizeof word);
}

static void apply_word_op(const fuzz_op *operation) {
    uint64_t first = word_at(fuzz.after, operation->first);
    uint64_t second = word_at(fuzz.after, operation->second);
    uint64_t delta = next_random();
    if (operation->kind == 1) put_word(fuzz.after, operation->first, first ^ delta);
    if (operation->kind == 2) put_word(fuzz.after, operation->first, second);
    if (operation->kind == 2) put_word(fuzz.after, operation->second, first);
    if (operation->kind == 3) put_word(fuzz.after, operation->first, first + delta);
    if (operation->kind == 3) put_word(fuzz.after, operation->second, word_at(fuzz.after, operation->second) - delta);
    if (operation->kind == 4) put_word(fuzz.after, operation->first, first ^ ((uint64_t)operation->value << 56));
    if (operation->kind == 5) put_word(fuzz.after, operation->second, first);
    if (operation->kind == 6) put_word(fuzz.after, operation->first, first + operation->value);
}

static void apply_op(const fuzz_op *operation) {
    uint32_t place = ((uint32_t)operation->first | (uint32_t)operation->second << 8) % fuzz.count;
    if (operation->kind == 0 || fuzz.count < WORD) {
        fuzz.after[fuzz.shift + place] ^= (unsigned char)(operation->value | 1u);
        return;
    }
    apply_word_op(operation);
}

static void open_case(const uint8_t *data, size_t size) {
    memset(&fuzz, 0, sizeof fuzz);
    fuzz.count = 1u + ((uint32_t)data[0] | (uint32_t)data[1] << 8) % LONGEST;
    fuzz.shift = data[2] % WORD;
    fuzz.split = ((uint32_t)data[3] * 7u) % (fuzz.count + 1u);
    fuzz.owned_bytes = ((uint32_t)data[3] * 3u) % (fuzz.count - fuzz.split + 2u);
    fuzz.stream = (uint64_t)data[4] << 32 | (uint64_t)size;
    fuzz.first_word = next_random() >> (data[4] % 64u);
    for (uint32_t index = 0; index < fuzz.count; index++) fuzz.before[fuzz.shift + index] = (unsigned char)next_random();
    memcpy(fuzz.after, fuzz.before, sizeof fuzz.after);
}

static bool inside_one_word(const unsigned char *before, const unsigned char *after) {
    uint32_t first = ROOM;
    uint32_t last = 0;
    for (uint32_t index = 0; index < fuzz.count; index++) {
        if (before[fuzz.shift + index] == after[fuzz.shift + index]) continue;
        if (first == ROOM) first = index;
        last = index;
    }
    return first / WORD == last / WORD;
}

static uint64_t split_digest(const unsigned char *bytes) {
    const unsigned char *start = bytes + fuzz.shift;
    uint64_t head = evstep_word_digest(start, fuzz.split);
    return evstep_word_chain(head, evstep_word_digest(start + fuzz.split, fuzz.count - fuzz.split));
}

static void compare(void) {
    const unsigned char *before = fuzz.before + fuzz.shift;
    const unsigned char *after = fuzz.after + fuzz.shift;
    bool crc_found = rawfile_crc32c(before, fuzz.count) != rawfile_crc32c(after, fuzz.count);
    bool words_found = evstep_word_digest(before, fuzz.count) != evstep_word_digest(after, fuzz.count);
    bool split_found = split_digest(fuzz.before) != split_digest(fuzz.after);
    if (memcmp(before, after, fuzz.count) == 0) return;
    require(words_found || !crc_found);
    require(split_found || !crc_found);
    if (inside_one_word(fuzz.before, fuzz.after)) require(words_found && split_found);
}

static uint64_t term_by_term(const unsigned char *bytes) {
    uint64_t sum = 0;
    for (uint32_t index = 0; index < fuzz.count; index += WORD) {
        uint64_t word = 0;
        memcpy(&word, bytes + index, fuzz.count - index < WORD ? fuzz.count - index : WORD);
        sum += evstep_word_term(word, fuzz.first_word + index / WORD);
    }
    return sum;
}

static evstep_tally tally_of(const unsigned char *bytes, bool whole) {
    evstep_tally tally = {.owned = bytes + fuzz.split, .owned_bytes = fuzz.owned_bytes, .whole = whole, .kept = 0,
                          .owned_terms = 0, .words = fuzz.first_word, .bytes = 0};
    evstep_state_tally(&tally, bytes, fuzz.count);
    return tally;
}

static void mask(const unsigned char *bytes, unsigned char *masked) {
    uint32_t last = fuzz.count - fuzz.split < fuzz.owned_bytes ? fuzz.count : fuzz.split + fuzz.owned_bytes;
    memcpy(masked, bytes, ROOM);
    if (fuzz.split < fuzz.count) memset(masked + fuzz.shift + fuzz.split, 0, last - fuzz.split);
}

static uint64_t kept_digest(const unsigned char *bytes) {
    const unsigned char *start = bytes + fuzz.shift;
    evstep_tally whole = tally_of(start, true);
    evstep_tally alone = tally_of(start, false);
    uint64_t sum = evstep_word_sum(start, fuzz.count, fuzz.first_word);
    require(sum == term_by_term(start));
    require(whole.kept + whole.owned_terms == sum && alone.owned_terms == whole.owned_terms);
    return evstep_word_close(whole.kept, whole.bytes);
}

static void compare_kept(void) {
    bool kept_found = kept_digest(fuzz.before) != kept_digest(fuzz.after);
    bool crc_found;
    mask(fuzz.before, fuzz.masked_before);
    mask(fuzz.after, fuzz.masked_after);
    crc_found = rawfile_crc32c(fuzz.masked_before + fuzz.shift, fuzz.count) !=
                rawfile_crc32c(fuzz.masked_after + fuzz.shift, fuzz.count);
    if (memcmp(fuzz.masked_before, fuzz.masked_after, ROOM) == 0) {
        require(!kept_found);
        return;
    }
    require(kept_found || !crc_found);
    if (inside_one_word(fuzz.masked_before, fuzz.masked_after)) require(kept_found);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t ops;
    if (size < HEAD_BYTES) return 0;
    open_case(data, size);
    ops = (size - HEAD_BYTES) / OP_BYTES;
    for (size_t index = 0; index < ops && index < MOST_OPS; index++) {
        const uint8_t *bytes = data + HEAD_BYTES + index * OP_BYTES;
        fuzz_op operation = {(uint8_t)(bytes[0] % OP_KINDS), bytes[1], bytes[2], bytes[3]};
        apply_op(&operation);
    }
    compare();
    compare_kept();
    return 0;
}
