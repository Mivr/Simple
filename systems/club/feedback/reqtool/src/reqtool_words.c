#include <string.h>

#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

static const char *const feature_words[] = {"unknown", "idea", "accepted", "planned", "in_progress",
                                            "implemented", "declined", "duplicate", "withdrawn"};
static const char *const bug_words[] = {"unknown", "reported", "confirmed", "planned", "in_progress",
                                        "fixed", "declined", "duplicate", "withdrawn"};

_Static_assert(sizeof feature_words / sizeof feature_words[0] == REQUESTS_STATUS_LAST + 1, "a word per status");
_Static_assert(sizeof bug_words / sizeof bug_words[0] == REQUESTS_STATUS_LAST + 1, "a word per status");

static const reqtool_status_word_t status_words[] = {
    {"open", REQTOOL_OPEN_WORD},
    {"idea", REQUESTS_STATUS_NEW},
    {"reported", REQUESTS_STATUS_NEW},
    {"accepted", REQUESTS_STATUS_ACCEPTED},
    {"confirmed", REQUESTS_STATUS_ACCEPTED},
    {"planned", REQUESTS_STATUS_PLANNED},
    {"in_progress", REQUESTS_STATUS_IN_PROGRESS},
    {"implemented", REQUESTS_STATUS_DONE},
    {"fixed", REQUESTS_STATUS_DONE},
    {"declined", REQUESTS_STATUS_DECLINED},
    {"duplicate", REQUESTS_STATUS_DUPLICATE},
    {"withdrawn", REQUESTS_STATUS_WITHDRAWN},
};

const char *reqtool_kind_word(uint8_t kind) {
    return kind == REQUESTS_BUG ? "bug" : "feature";
}

const char *reqtool_status_word(uint8_t kind, uint8_t status) {
    if (status > REQUESTS_STATUS_LAST) status = 0;
    return kind == REQUESTS_BUG ? bug_words[status] : feature_words[status];
}

static char normal_byte(char byte) {
    if (byte >= 'A' && byte <= 'Z') return (char)(byte - 'A' + 'a');
    if (byte == ' ' || byte == '-') return '_';
    return byte;
}

static bool same_word(core_str_t given, const char *word) {
    size_t at, len = strlen(word);
    if (given.len != len) return false;
    for (at = 0; at < len; at++) {
        if (normal_byte(given.ptr[at]) != word[at]) return false;
    }
    return true;
}

bool reqtool_find_status(core_str_t word, bool open_allowed, reqtool_status_word_t *found) {
    size_t at;
    for (at = 0; at < sizeof status_words / sizeof status_words[0]; at++) {
        if (!same_word(word, status_words[at].word)) continue;
        if (status_words[at].status == REQTOOL_OPEN_WORD && !open_allowed) return false;
        *found = status_words[at];
        return true;
    }
    return false;
}

bool reqtool_find_kind(core_str_t word, uint8_t *kind) {
    if (same_word(word, "feature")) {
        *kind = REQUESTS_FEATURE;
        return true;
    }
    if (same_word(word, "bug")) {
        *kind = REQUESTS_BUG;
        return true;
    }
    return false;
}
