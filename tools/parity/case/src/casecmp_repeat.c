#include <string.h>

#include "tools/parity/case/casecmp.h"
#include "tools/parity/case/src/case_internal.h"

enum { WORD_STATUS = 3, WORDS_OF_CALL = 3, EMPTY_BYTES = 2 };

static const char params_mark[] = "\"params\":[";

typedef struct repeat_scan {
    core_str_t wanted;
    core_str_t target;
    core_str_t before;
    core_str_t after;
    bool has_target;
    bool has_before;
    bool has_after;
} repeat_scan;

static bool next_word(core_str_t *rest, core_str_t *word) {
    if (rest->len == 0) return false;
    if (!core_str_split_once(*rest, core_str_from_cstr(" "), word, rest)) {
        *word = *rest;
        rest->len = 0;
    }
    return true;
}

static bool word_of(core_str_t line, uint32_t index, core_str_t *word) {
    core_str_t rest = line;
    for (uint32_t count = 0; count <= index; count++) {
        if (!next_word(&rest, word)) return false;
    }
    return true;
}

static core_str_t after_words(core_str_t line, uint32_t count) {
    core_str_t rest = line;
    core_str_t word;
    for (uint32_t index = 0; index < count; index++) {
        if (!next_word(&rest, &word)) return (core_str_t){NULL, 0};
    }
    return rest;
}

bool casecmp_repeat_line(core_str_t line) {
    core_str_t word;
    if (!word_of(line, 0, &word) || !core_str_eq(word, core_str_from_cstr("exchange"))) return false;
    return word_of(line, WORD_STATUS, &word) && core_str_eq(word, core_str_from_cstr("0"));
}

static bool same_call(core_str_t one, core_str_t other) {
    for (uint32_t index = 0; index < WORDS_OF_CALL; index++) {
        core_str_t first;
        core_str_t second;
        if (!word_of(one, index, &first) || !word_of(other, index, &second) || !core_str_eq(first, second)) return false;
    }
    return true;
}

static bool same_request(core_str_t one, core_str_t other) {
    return core_str_eq(after_words(one, WORD_STATUS + 1u), after_words(other, WORD_STATUS + 1u));
}

static bool cold_request(core_str_t line) {
    core_str_t head;
    core_str_t rest;
    size_t index = 0;
    if (!core_str_split_once(line, core_str_from_cstr(params_mark), &head, &rest)) return false;
    while (index + EMPTY_BYTES <= rest.len && rest.ptr[index] == '"' && rest.ptr[index + 1u] == '"') {
        index += EMPTY_BYTES;
        if (index < rest.len && rest.ptr[index] == ']') return true;
        if (index >= rest.len || rest.ptr[index] != ',') return false;
        index++;
    }
    return false;
}

static void scan_line(repeat_scan *scan, core_str_t line, uint32_t number, uint32_t wanted_line) {
    if (number == wanted_line) {
        scan->target = line;
        scan->has_target = true;
        return;
    }
    if (!same_call(line, scan->wanted) || cold_request(line)) return;
    if (number < wanted_line) {
        scan->before = line;
        scan->has_before = true;
        return;
    }
    if (!scan->has_after) {
        scan->after = line;
        scan->has_after = true;
    }
}

bool casecmp_repeat_fits(core_str_t new_dump, uint32_t wanted_line, core_str_t wanted) {
    repeat_scan scan = {.wanted = wanted};
    core_str_t rest = new_dump;
    core_str_t line;
    uint32_t number = 0;
    while (rest.len > 0) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            line = rest;
            rest.len = 0;
        }
        number++;
        scan_line(&scan, line, number, wanted_line);
    }
    if (!scan.has_target || !core_str_eq(scan.target, wanted) || !casecmp_repeat_line(wanted)) return false;
    return (scan.has_before && same_request(scan.before, wanted)) || (scan.has_after && same_request(scan.after, wanted));
}
