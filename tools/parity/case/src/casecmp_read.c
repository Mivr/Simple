#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/parity/case/casecmp.h"
#include "tools/parity/case/src/case_internal.h"

typedef enum { EXPECT_HEAD = 0, EXPECT_OLD = 1, EXPECT_NEW = 2 } expectation;

typedef struct accepted_reader {
    casecmp_accepted *accepted;
    core_buf_t *why;
    uint32_t number;
    uint32_t expecting;
} accepted_reader;

static const char head_text[] = "an entry starts with case <id> step <n> or case <id> dump <selector>";

static bool refuse(const accepted_reader *reader, const char *text) {
    core_buf_put_str(reader->why, core_str_from_cstr("accepted line "));
    core_buf_put_u64(reader->why, reader->number);
    core_buf_put_str(reader->why, core_str_from_cstr(": "));
    core_buf_put_str(reader->why, core_str_from_cstr(text));
    return false;
}

static bool next_word(core_str_t *rest, core_str_t *word) {
    return core_str_split_once(*rest, core_str_from_cstr(" "), word, rest);
}

static bool selector_valid(core_str_t selector) {
    if (selector.len == 0) {
        return false;
    }
    for (size_t index = 0; index < selector.len; index++) {
        unsigned char byte = (unsigned char)selector.ptr[index];
        if (byte <= 0x20u || byte == 0x7Fu) {
            return false;
        }
    }
    return true;
}

static bool read_place(accepted_reader *reader, casecmp_entry *entry, core_str_t place, core_str_t rest) {
    uint64_t step;
    if (core_str_eq(place, core_str_from_cstr("dump"))) {
        entry->place = CASECMP_AT_DUMP;
        entry->selector = rest;
        return selector_valid(rest) ? true : refuse(reader, "the selector is empty or holds a space or a control byte");
    }
    if (!core_str_eq(place, core_str_from_cstr("step"))) {
        return refuse(reader, head_text);
    }
    if (!core_parse_u64(rest, &step) || step < 1u || step > CASE_STEPS) {
        return refuse(reader, "the step is not 1 to 4096");
    }
    entry->place = CASECMP_AT_STEP;
    entry->step = (uint32_t)step;
    return true;
}

static bool open_entry(accepted_reader *reader, casecmp_entry **out) {
    casecmp_accepted *accepted = reader->accepted;
    if (accepted->count >= CASECMP_ENTRIES) {
        return refuse(reader, "there are more than 4096 entries");
    }
    *out = &accepted->entry[accepted->count];
    memset(*out, 0, sizeof **out);
    (*out)->line = reader->number;
    return true;
}

static bool read_head(accepted_reader *reader, core_str_t line) {
    casecmp_entry *entry;
    core_str_t rest = line;
    core_str_t lead;
    core_str_t place;
    if (!next_word(&rest, &lead) || !core_str_eq(lead, core_str_from_cstr("case"))) {
        return refuse(reader, head_text);
    }
    if (!open_entry(reader, &entry)) {
        return false;
    }
    if (!next_word(&rest, &entry->case_id) || !next_word(&rest, &place)) {
        return refuse(reader, head_text);
    }
    if (!case_id_valid(entry->case_id)) {
        return refuse(reader, "the case id is not 1 to 64 bytes of A-Z, a-z, 0-9, _, . and -");
    }
    return read_place(reader, entry, place, rest);
}

static bool read_side(accepted_reader *reader, core_str_t line, const char *lead, core_str_t *side) {
    core_str_t prefix = core_str_from_cstr(lead);
    if (!core_str_starts_with(line, prefix)) {
        return refuse(reader, reader->expecting == EXPECT_OLD ? "old <line> must follow the case line of an entry"
                                                              : "new <line> must follow the old line of an entry");
    }
    *side = (core_str_t){line.ptr + prefix.len, line.len - prefix.len};
    return true;
}

static const char reorder_text[] = "an entry that pairs two different exchanges (a reorder) is accepted only between two GET reads";

static bool word_at(core_str_t line, uint32_t index, core_str_t *word) {
    core_str_t rest = line;
    for (uint32_t count = 0; count <= index; count++) {
        if (!next_word(&rest, word)) {
            return false;
        }
    }
    return true;
}

static bool word_equal(core_str_t line, uint32_t index, const char *text) {
    core_str_t word;
    return word_at(line, index, &word) && core_str_eq(word, core_str_from_cstr(text));
}

static bool same_word(core_str_t first, core_str_t second, uint32_t index) {
    core_str_t one;
    core_str_t other;
    return word_at(first, index, &one) && word_at(second, index, &other) && core_str_eq(one, other);
}

static bool reorder_allowed(const casecmp_entry *entry) {
    core_str_t old_line = entry->old_line;
    core_str_t new_line = entry->new_line;
    if (entry->place != CASECMP_AT_DUMP || !word_equal(old_line, 0, "exchange") || !word_equal(new_line, 0, "exchange")) {
        return true;
    }
    if (same_word(old_line, new_line, 1) && same_word(old_line, new_line, 2)) {
        return true;
    }
    return word_equal(old_line, 4, "GET") && word_equal(new_line, 4, "GET");
}

static bool read_line(accepted_reader *reader, core_str_t line) {
    casecmp_entry *entry = &reader->accepted->entry[reader->accepted->count];
    if (reader->expecting == EXPECT_HEAD) {
        if (line.len == 0 || line.ptr[0] == '#') {
            return true;
        }
        reader->expecting = EXPECT_OLD;
        return read_head(reader, line);
    }
    if (reader->expecting == EXPECT_OLD) {
        reader->expecting = EXPECT_NEW;
        return read_side(reader, line, "old ", &entry->old_line);
    }
    reader->expecting = EXPECT_HEAD;
    reader->accepted->count++;
    if (!read_side(reader, line, "new ", &entry->new_line)) {
        return false;
    }
    return reorder_allowed(entry) ? true : refuse(reader, reorder_text);
}

static bool read_lines(accepted_reader *reader, core_str_t bytes) {
    size_t start = 0;
    while (start < bytes.len) {
        const char *feed = memchr(bytes.ptr + start, '\n', bytes.len - start);
        size_t end = feed == NULL ? bytes.len : (size_t)(feed - bytes.ptr);
        reader->number++;
        if (!read_line(reader, (core_str_t){bytes.ptr + start, end - start})) {
            return false;
        }
        start = end + 1u;
    }
    if (reader->expecting != EXPECT_HEAD) {
        return refuse(reader, "the accepted differences end inside an entry");
    }
    return true;
}

case_rc casecmp_read(casecmp_accepted *accepted, core_str_t bytes, core_buf_t *why) {
    accepted_reader reader = {accepted, why, 0, EXPECT_HEAD};
    if (accepted == NULL || why == NULL || (bytes.ptr == NULL && bytes.len > 0)) {
        return CASE_E_ARG;
    }
    accepted->count = 0;
    if (bytes.len > CASECMP_ACCEPTED_BYTES) {
        core_buf_put_str(why, core_str_from_cstr("the accepted differences are larger than 4194304 bytes"));
        return CASE_E_TOO_LARGE;
    }
    if (!read_lines(&reader, bytes)) {
        accepted->count = 0;
        return CASE_E_INVALID;
    }
    return CASE_OK;
}
