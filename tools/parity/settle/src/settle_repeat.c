#include <string.h>

#include "tools/parity/settle/src/settle_internal.h"

enum { OPERATION_WORD = 2, STATUS_WORD = 3, STAMP_BYTES = 16 };

static const char series_mark[] = "query.select.";

static const char website_mark[] = "website: ";
static const char pulled_mark[] = "last successful pull ";
static const char failed_mark[] = "last failure ";

static bool unanswered(core_str_t text) {
    core_str_t word;
    if (!settle_word_at(text, 0, &word) || !core_str_eq(word, core_str_from_cstr("exchange"))) return false;
    return settle_word_at(text, STATUS_WORD, &word) && core_str_eq(word, core_str_from_cstr("0"));
}

static bool series_poll(core_str_t text) {
    core_str_t operation;
    return settle_word_at(text, OPERATION_WORD, &operation) && core_str_starts_with(operation, core_str_from_cstr(series_mark));
}

bool settle_repeat_find(const settle_poll *poll, uint32_t *index) {
    for (uint32_t place = 0; place < poll->pairs; place++) {
        const settle_pair *pair = &poll->pair[place];
        if (!pair->has_new || !unanswered(pair->new_text) || !series_poll(pair->new_text)) continue;
        if (pair->has_old && core_str_eq(pair->old_text, pair->new_text)) continue;
        *index = place;
        return true;
    }
    return false;
}

static size_t mark_after(core_str_t text, size_t from, const char *mark) {
    core_str_t rest = {text.ptr + from, text.len - from};
    size_t found = core_str_find(rest, core_str_from_cstr(mark));
    return found == CORE_NPOS ? CORE_NPOS : from + found + strlen(mark);
}

static void mask_stamp(char *room, size_t length, size_t start) {
    if (start == CORE_NPOS || start + STAMP_BYTES > length || room[start] < '0' || room[start] > '9') return;
    memset(room + start, 'X', STAMP_BYTES);
}

bool settle_website_masked(core_str_t text, char *room, size_t size, core_str_t *out) {
    size_t website;
    if (text.len > size) return false;
    memcpy(room, text.ptr, text.len);
    *out = (core_str_t){room, text.len};
    website = mark_after(text, 0, website_mark);
    if (website == CORE_NPOS) return false;
    mask_stamp(room, text.len, mark_after(text, website, pulled_mark));
    mask_stamp(room, text.len, mark_after(text, website, failed_mark));
    return true;
}
