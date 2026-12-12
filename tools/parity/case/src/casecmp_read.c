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
    uint32_t leads;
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

static const char class_text[] = "the word after the selector is poll-edge or restart-cut, given only to exchange entries";
static const char lead_text[] = "a lead entry reads lead CU<n> <cause>: a ruling and the written cause";

static bool reference_valid(core_str_t reference) {
    core_str_t mark = core_str_from_cstr("CU");
    uint64_t number;
    if (!core_str_starts_with(reference, mark)) return false;
    return core_parse_u64((core_str_t){reference.ptr + mark.len, reference.len - mark.len}, &number) && number > 0;
}

static bool lead_case_seen(const accepted_reader *reader, const casecmp_entry *entry) {
    const casecmp_accepted *accepted = reader->accepted;
    for (uint32_t index = 0; index < accepted->count; index++) {
        const casecmp_entry *other = &accepted->entry[index];
        if (other->kind == CASECMP_LEAD && core_str_eq(other->case_id, entry->case_id)) return true;
    }
    return false;
}

static bool read_lead(accepted_reader *reader, casecmp_entry *entry, core_str_t rest) {
    if (!next_word(&rest, &entry->reference) || !reference_valid(entry->reference) || rest.len == 0) {
        return refuse(reader, lead_text);
    }
    entry->kind = CASECMP_LEAD;
    if (!lead_case_seen(reader, entry)) reader->leads++;
    if (reader->leads > CASECMP_LEAD_MOST) return refuse(reader, "lead entries name more than 5 cases");
    entry->cause = rest;
    return true;
}

static const char repeat_text[] = "an unanswered-repeat entry reads unanswered-repeat <new dump line>, one per case";

static bool repeat_taken(const accepted_reader *reader, const casecmp_entry *entry) {
    const casecmp_accepted *accepted = reader->accepted;
    for (uint32_t index = 0; index < accepted->count; index++) {
        const casecmp_entry *other = &accepted->entry[index];
        if (other->kind == CASECMP_UNANSWERED_REPEAT && core_str_eq(other->case_id, entry->case_id)) return true;
    }
    return false;
}

static bool read_repeat(accepted_reader *reader, casecmp_entry *entry, core_str_t rest) {
    uint64_t line;
    if (!core_parse_u64(rest, &line) || line < 1u || line > UINT32_MAX || repeat_taken(reader, entry)) return refuse(reader, repeat_text);
    if (!core_str_eq(entry->selector, core_str_from_cstr("exchange"))) return refuse(reader, repeat_text);
    entry->kind = CASECMP_UNANSWERED_REPEAT;
    entry->step = line & UINT32_MAX;
    return true;
}

static bool read_class(accepted_reader *reader, casecmp_entry *entry, core_str_t named) {
    core_str_t mark = core_str_from_cstr("lead ");
    core_str_t repeat = core_str_from_cstr("unanswered-repeat ");
    if (core_str_starts_with(named, mark)) return read_lead(reader, entry, (core_str_t){named.ptr + mark.len, named.len - mark.len});
    if (core_str_starts_with(named, repeat)) return read_repeat(reader, entry, (core_str_t){named.ptr + repeat.len, named.len - repeat.len});
    if (core_str_eq(named, core_str_from_cstr("poll-edge"))) {
        entry->kind = CASECMP_POLL_EDGE;
    } else if (core_str_eq(named, core_str_from_cstr("restart-cut"))) {
        entry->kind = CASECMP_RESTART_CUT;
    } else {
        return refuse(reader, class_text);
    }
    return core_str_eq(entry->selector, core_str_from_cstr("exchange")) ? true : refuse(reader, class_text);
}

static bool read_selector(accepted_reader *reader, casecmp_entry *entry, core_str_t rest) {
    core_str_t word;
    core_str_t tail;
    entry->selector = rest;
    if (core_str_split_once(rest, core_str_from_cstr(" "), &word, &tail)) {
        entry->selector = word;
        if (!read_class(reader, entry, tail)) {
            return false;
        }
    }
    return selector_valid(entry->selector) ? true : refuse(reader, "the selector is empty or holds a space or a control byte");
}

static bool read_step(accepted_reader *reader, casecmp_entry *entry, core_str_t rest) {
    uint64_t step;
    core_str_t number = rest;
    core_str_t tail = {NULL, 0};
    core_str_t mark = core_str_from_cstr("lead ");
    bool classed = core_str_split_once(rest, core_str_from_cstr(" "), &number, &tail);
    if (!core_parse_u64(number, &step) || step < 1u || step > CASE_STEPS) {
        return refuse(reader, "the step is not 1 to 4096");
    }
    entry->place = CASECMP_AT_STEP;
    entry->step = (uint32_t)step;
    if (!classed) return true;
    if (!core_str_starts_with(tail, mark)) return refuse(reader, lead_text);
    return read_lead(reader, entry, (core_str_t){tail.ptr + mark.len, tail.len - mark.len});
}

static bool read_place(accepted_reader *reader, casecmp_entry *entry, core_str_t place, core_str_t rest) {
    if (core_str_eq(place, core_str_from_cstr("dump"))) {
        entry->place = CASECMP_AT_DUMP;
        return read_selector(reader, entry, rest);
    }
    if (!core_str_eq(place, core_str_from_cstr("step"))) {
        return refuse(reader, head_text);
    }
    return read_step(reader, entry, rest);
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

static const char lacks_text[] =
    "a side of none (a line one side lacks) is allowed only in a poll-edge, restart-cut or lead entry, on one side, the other an "
    "exchange";

static bool classed_exchange(const casecmp_entry *entry) {
    return entry->kind == CASECMP_POLL_EDGE || entry->kind == CASECMP_RESTART_CUT;
}

static bool lacks(const casecmp_entry *entry, core_str_t side) {
    bool may_lack = classed_exchange(entry) || entry->kind == CASECMP_LEAD;
    return may_lack && core_str_eq(side, core_str_from_cstr("none"));
}

static bool exchange_side(const casecmp_entry *entry, core_str_t side) {
    return lacks(entry, side) || word_equal(side, 0, "exchange");
}

static bool repeat_allowed(accepted_reader *reader, const casecmp_entry *entry) {
    if (core_str_eq(entry->old_line, core_str_from_cstr("none")) && casecmp_repeat_line(entry->new_line)) return true;
    return refuse(reader, "an unanswered-repeat entry names old none and a new exchange of status 0");
}

static bool classed_allowed(accepted_reader *reader, const casecmp_entry *entry) {
    bool old_lacks = lacks(entry, entry->old_line);
    bool new_lacks = lacks(entry, entry->new_line);
    if ((old_lacks && new_lacks) || !exchange_side(entry, entry->old_line) || !exchange_side(entry, entry->new_line)) {
        return refuse(reader, lacks_text);
    }
    if (entry->kind == CASECMP_POLL_EDGE && !old_lacks && !new_lacks) {
        return refuse(reader, "a poll-edge entry names a line one side lacks");
    }
    return true;
}

static const char named_text[] = "a lead dump entry names each line whole: its selector is the first word of every line it names";

static bool names_side(const casecmp_entry *entry, core_str_t side) {
    core_str_t word;
    if (lacks(entry, side)) return true;
    return word_at(side, 0, &word) && core_str_eq(word, entry->selector);
}

static bool lead_allowed(accepted_reader *reader, const casecmp_entry *entry) {
    bool named = names_side(entry, entry->old_line) && names_side(entry, entry->new_line);
    if (entry->place == CASECMP_AT_DUMP && !named) return refuse(reader, named_text);
    if (!lacks(entry, entry->old_line) && !lacks(entry, entry->new_line)) return true;
    return classed_allowed(reader, entry);
}

static bool plain_allowed(accepted_reader *reader, const casecmp_entry *entry) {
    core_str_t none = core_str_from_cstr("none");
    if (core_str_eq(entry->old_line, none) || core_str_eq(entry->new_line, none)) return refuse(reader, lacks_text);
    return reorder_allowed(entry) ? true : refuse(reader, reorder_text);
}

static bool entry_allowed(accepted_reader *reader, const casecmp_entry *entry) {
    if (entry->kind == CASECMP_UNANSWERED_REPEAT) return repeat_allowed(reader, entry);
    if (entry->kind == CASECMP_LEAD) return lead_allowed(reader, entry);
    if (!classed_exchange(entry)) return plain_allowed(reader, entry);
    return classed_allowed(reader, entry);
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
    return entry_allowed(reader, entry);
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
    accepted_reader reader = {accepted, why, 0, EXPECT_HEAD, 0};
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
