#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/sync/sync_view/src/sync_view_glue.h"

static const char *const sync_view_names[SYNC_VIEW_ADAPTERS] = {"pos", "access", "website", "viva"};

static const char *const sync_view_outcome_words[] = {
    [OUTCALL_OUTCOME_REFUSED] = "refused by the outside system",
    [OUTCALL_OUTCOME_UNREACHABLE] = "could not reach the outside system",
    [OUTCALL_OUTCOME_TIMEOUT] = "timed out",
    [OUTCALL_OUTCOME_BAD_ANSWER] = "the answer could not be read",
    [OUTCALL_OUTCOME_TOO_LARGE] = "the answer was too large",
    [OUTCALL_OUTCOME_UNAUTHORIZED] = "the credentials were refused",
    [OUTCALL_OUTCOME_LIMITED] = "the outside system asked to slow down",
    [OUTCALL_OUTCOME_NOT_CONFIGURED] = "not configured",
};

const char *sync_view_name_of(unsigned adapter) {
    return adapter < SYNC_VIEW_ADAPTERS ? sync_view_names[adapter] : "";
}

void sync_view_put_outcome(rows *builder, uint8_t outcome) {
    size_t known = sizeof sync_view_outcome_words / sizeof sync_view_outcome_words[0];
    if (outcome < known && sync_view_outcome_words[outcome] != NULL) {
        rows_literal(builder, sync_view_outcome_words[outcome]);
        return;
    }
    rows_literal(builder, "unknown outcome ");
    rows_unsigned(builder, SYNC_VIEW_KEY_OUTCOME, outcome);
}

void sync_view_fill_bad_arguments(rows *builder, const void *subject) {
    const sync_view_subject *view_subject = subject;
    rows_begin(builder, SYNC_VIEW_SHAPE_TEXT);
    rows_text(builder, SYNC_VIEW_KEY_TEXT, view_subject->text);
}

void sync_view_fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, SYNC_VIEW_SHAPE_TEXT);
    rows_literal(builder, "Failed: the sync status is not available.");
}
