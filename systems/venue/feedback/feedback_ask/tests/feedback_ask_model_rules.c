#include <stdio.h>
#include <string.h>

#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_model.h"

void feedback_ask_model_fail(model_verdict *verdict, const char *text) {
    if (verdict->failed) return;
    verdict->failed = true;
    (void)snprintf(verdict->text, sizeof verdict->text, "%s", text);
}

static char built[MODEL_TEXT_CAP];
static char filler[MODEL_VALUE_CAP];

static void fail_named(model_verdict *verdict, const char *name, const char *rest) {
    char *text = built;
    (void)snprintf(text, sizeof built, "%s%s", name, rest);
    feedback_ask_model_fail(verdict, text);
}

static void accept(model_value *value, const char *bytes, size_t length) {
    value->given = true;
    value->length = length < sizeof value->bytes ? length : sizeof value->bytes;
    memcpy(value->bytes, bytes, value->length);
}

static void too_long(model_verdict *verdict, const model_text_rule *rule, uint32_t length) {
    char *text = built;
    (void)snprintf(text, sizeof built,
                   "%s is too long: %u bytes, the limit is %u bytes of UTF-8 (a Latin letter, digit or space is 1 "
                   "byte, a Cyrillic letter 2, most emoji 4); shorten it by at least %u bytes",
                   rule->name, (unsigned)length, (unsigned)rule->high, (unsigned)(length - rule->high));
    feedback_ask_model_fail(verdict, text);
}

static void long_text(model_verdict *verdict, const model_text_rule *rule, model_value *value) {
    if (value->long_bytes > rule->high) {
        too_long(verdict, rule, value->long_bytes);
        return;
    }
    memset(filler, 'x', value->long_bytes);
    accept(value, filler, value->long_bytes);
}

static bool refused_shape(const model_pick *pick, const model_text_rule *rule) {
    return pick->shape == MODEL_BAD || (pick->shape == MODEL_BAD_LINE && !rule->lines);
}

void feedback_ask_model_text(model_verdict *verdict, const model_pick *pick, const model_text_rule *rule, model_value *value) {
    value->given = false;
    value->length = 0;
    if (verdict->failed) return;
    if (pick->shape == MODEL_ABSENT) {
        if (rule->required) fail_named(verdict, rule->name, " is required");
    } else if (pick->shape == MODEL_WRONG) {
        fail_named(verdict, rule->name, " must be a string");
    } else if (refused_shape(pick, rule)) {
        feedback_ask_model_fail(verdict, rule->bad);
    } else if (pick->shape == MODEL_EMPTY && rule->nonempty) {
        fail_named(verdict, rule->name, " must not be empty");
    } else if (pick->shape == MODEL_LONG) {
        long_text(verdict, rule, value);
    } else {
        accept(value, pick->value, strlen(pick->value));
    }
}

bool feedback_ask_model_exists(const requests_book *book, uint32_t request) {
    uint32_t known = book->n_requests < FEEDBACK_CAP ? book->n_requests : FEEDBACK_CAP;
    return request >= 1u && request <= known;
}

uint32_t feedback_ask_model_id(model_verdict *verdict, const model_pick *pick, const char *name, const requests_book *book) {
    char *text = built;
    if (verdict->failed) return 0;
    if (pick->shape == MODEL_ABSENT) {
        fail_named(verdict, name, " is required");
        return 0;
    }
    if (pick->shape != MODEL_GOOD) {
        fail_named(verdict, name, " must be a request id such as R-12");
        return 0;
    }
    if (!feedback_ask_model_exists(book, pick->number)) {
        (void)snprintf(text, sizeof built, "%s: there is no request R-%u", name, (unsigned)pick->number);
        feedback_ask_model_fail(verdict, text);
    }
    return pick->number;
}

static bool entry_fits(const requests_entry *entry, uint32_t author, uint16_t statuses, uint8_t kind) {
    if (author != 0u && entry->author != author) return false;
    if (kind != 0u && entry->kind != kind) return false;
    if (statuses == 0u) return true;
    return entry->status < 16u && ((statuses >> entry->status) & 1u) != 0u;
}

size_t feedback_ask_model_matches(const requests_book *book, uint32_t author, uint16_t statuses, uint8_t kind) {
    uint32_t known = book->n_requests < FEEDBACK_CAP ? book->n_requests : FEEDBACK_CAP;
    size_t total = 0;
    for (uint32_t index = 0; index < known; index++) {
        if (entry_fits(&book->request[index], author, statuses, kind)) total++;
    }
    return total;
}

size_t model_comments(const requests_book *book, uint32_t request) {
    uint32_t known = book->n_comments < FEEDBACK_COMMENTS_CAP ? book->n_comments : FEEDBACK_COMMENTS_CAP;
    size_t total = 0;
    for (uint32_t index = 0; index < known; index++) {
        if (book->comment[index].request == request) total++;
    }
    return total;
}

int64_t model_range(model_verdict *verdict, const model_pick *pick, const model_bounds *bounds) {
    char *text = built;
    if (verdict->failed || pick->shape == MODEL_ABSENT) return bounds->fallback;
    if (pick->shape == MODEL_GOOD && pick->integer >= bounds->low && pick->integer <= bounds->high) {
        return pick->integer;
    }
    (void)snprintf(text, sizeof built, "%s must be an integer from %lld to %lld", bounds->name, (long long)bounds->low,
                   (long long)bounds->high);
    feedback_ask_model_fail(verdict, text);
    return bounds->fallback;
}
