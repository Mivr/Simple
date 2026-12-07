#include <string.h>

#include "systems/venue/feedback/feedback_view/tests/feedback_view_model.h"

static void broken(const model_case *current, model_text *out) {
    uint16_t tool = current->answered->call.ticket.tool;
    out->length = 0;
    out->is_error = true;
    if (tool == FEEDBACK_TOOL_LIST_REQUESTS || tool == FEEDBACK_TOOL_GET_REQUEST) {
        model_put_text(out, "the requests are not available\n");
    } else {
        model_put_text(out, "the server could not store the change; nothing was changed\n");
    }
}

static void put_tail(const model_case *current, model_text *out) {
    out->is_error = true;
    feedback_view_model_put(out, (const char *)current->tail, current->tail_bytes);
    if (current->tail_bytes == 0 || current->tail[current->tail_bytes - 1u] != '\n') model_put_text(out, "\n");
}

static void put_limit(model_text *out, const char *before, uint64_t limit, const char *after) {
    model_put_text(out, before);
    feedback_view_model_put_number(out, limit);
    model_put_text(out, after);
}

static bool put_store(model_text *out, uint8_t reason) {
    if (reason == FEEDBACK_REJECT_FULL) {
        put_limit(out, "the list of requests is full (", 1024, " requests); nothing was added. Tell the operator.");
    } else if (reason == FEEDBACK_REJECT_COMMENTS_FULL) {
        put_limit(out, "there is no room for more comments (", 4096, " in all); the comment was not added. Tell the operator.");
    } else if (reason == FEEDBACK_REJECT_CHANGES_FULL) {
        put_limit(out, "there is no room for more status changes and edits (", 4096, " in all); nothing was changed. Tell the operator.");
    } else {
        return false;
    }
    return true;
}

static void put_bad_duplicate(const model_case *current, model_text *out) {
    uint32_t named = current->answered->duplicate_of;
    const requests_entry *original = feedback_view_model_find(current, named);
    uint32_t again = original == NULL ? 0 : original->duplicate_of;
    model_put_id(out, named);
    model_put_text(out, " is itself a duplicate of ");
    model_put_id(out, again);
    model_put_text(out, "; name ");
    model_put_id(out, again);
    model_put_text(out, " as duplicate_of instead.");
}

static bool put_request_reason(const model_case *current, model_text *out, const requests_entry *entry) {
    uint8_t reason = current->answered->reason;
    uint32_t request = current->answered->request;
    if (entry == NULL) return false;
    if (reason == FEEDBACK_REJECT_NOT_AUTHOR) {
        model_put_text(out, "only the author of ");
        model_put_id(out, request);
        model_put_text(out, ", ");
        model_put_name(current, out, entry->author);
        model_put_text(out, ", can edit or withdraw it; you can comment on it instead.");
        return true;
    }
    if (reason == FEEDBACK_REJECT_WITHDRAWN) {
        model_put_id(out, request);
        model_put_text(out, " was withdrawn by its author, ");
        model_put_name(current, out, entry->author);
        model_put_text(out, "; only the author can reopen it.");
        return true;
    }
    if (reason != FEEDBACK_REJECT_CLOSED && reason != FEEDBACK_REJECT_SAME_STATUS) return false;
    model_put_id(out, request);
    model_put_text(out, reason == FEEDBACK_REJECT_CLOSED ? " is " : " is already ");
    model_put_status(out, entry);
    model_put_text(out, reason == FEEDBACK_REJECT_CLOSED ? "; it can be edited or withdrawn only while it is open." : ".");
    return true;
}

static void put_reason(const model_case *current, model_text *out, const requests_entry *entry) {
    uint8_t reason = current->answered->reason;
    if (put_store(out, reason)) return;
    if (reason == FEEDBACK_REJECT_BAD_DUPLICATE) {
        put_bad_duplicate(current, out);
        return;
    }
    if (put_request_reason(current, out, entry)) return;
    put_limit(out, "the server refused the command (reason ", reason,
              "); nothing was changed. This is a fault of the server: report it with report_bug.");
}

static void refused(const model_case *current, model_text *out) {
    const feedback_answered *answered = current->answered;
    if (answered->reason == 0) {
        if (current->tail_bytes == 0) broken(current, out);
        else put_tail(current, out);
        return;
    }
    out->is_error = true;
    if (answered->reason == FEEDBACK_REJECT_NOBODY) {
        model_put_text(out, "Refused: you are not signed in as a person; nothing was changed.\n");
        return;
    }
    model_put_text(out, "Refused: ");
    put_reason(current, out, feedback_view_model_find(current, answered->request));
    model_put_text(out, "\n");
    model_put_line(current, out, answered->request);
}

static bool latest_edit(const model_case *current, uint8_t *edits) {
    size_t known = current->book->n_changes < FEEDBACK_CHANGES_CAP ? current->book->n_changes : FEEDBACK_CHANGES_CAP;
    bool found = false;
    for (size_t place = 0; place < known; place++) {
        if (current->book->change[place].request != current->answered->request) continue;
        *edits = current->book->change[place].edits;
        found = true;
    }
    return found && *edits != 0;
}

static void put_whole(const model_case *current, model_text *out, const char *whole) {
    model_put_text(out, whole);
    model_put_line(current, out, current->answered->request);
}

static void changed_add(const model_case *current, model_text *out) {
    bool partial = current->answered->missing != 0;
    out->is_error = partial;
    model_put_text(out, "Added ");
    model_put_id(out, current->answered->request);
    if (!partial) {
        put_whole(current, out, ".\n");
        return;
    }
    model_put_text(out, ", but its text was not fully stored; call edit_request with id ");
    model_put_id(out, current->answered->request);
    put_whole(current, out, " and the same title and body to send it again.\n");
}

static void changed_comment(const model_case *current, model_text *out) {
    bool partial = current->answered->missing != 0;
    out->is_error = partial;
    model_put_text(out, "Comment added to ");
    model_put_id(out, current->answered->request);
    put_whole(current, out, partial ? ", but its text was not fully stored; add it again with comment_on_request.\n" : ".\n");
}

static void changed_edit(const model_case *current, model_text *out, uint8_t edits) {
    bool partial = current->answered->missing != 0;
    out->is_error = partial;
    model_put_text(out, "Edited ");
    model_put_id(out, current->answered->request);
    if (partial) {
        put_whole(current, out, ", but the new text was not fully stored; call edit_request again with the same text.\n");
        return;
    }
    model_put_text(out, edits == FEEDBACK_EDITS_ALL ? " (the title and the body" : edits == FEEDBACK_EDITS_TITLE ? " (the title" : " (the body");
    put_whole(current, out, ").\n");
}

static void changed_move(const model_case *current, model_text *out, const requests_entry *entry) {
    model_put_text(out, "Status of ");
    model_put_id(out, current->answered->request);
    model_put_text(out, ": ");
    model_put_text(out, model_status_name(entry->kind, entry->prev_status));
    model_put_text(out, " -> ");
    model_put_status(out, entry);
    put_whole(current, out, ".\n");
}

static void changed(const model_case *current, model_text *out) {
    const feedback_answered *answered = current->answered;
    const requests_entry *entry = feedback_view_model_find(current, answered->request);
    uint8_t edits = 0;
    uint16_t tool = answered->call.ticket.tool;
    if (entry == NULL || (tool == FEEDBACK_TOOL_EDIT_REQUEST && !latest_edit(current, &edits))) {
        broken(current, out);
    } else if (tool == FEEDBACK_TOOL_REQUEST_FEATURE || tool == FEEDBACK_TOOL_REPORT_BUG) {
        changed_add(current, out);
    } else if (tool == FEEDBACK_TOOL_COMMENT_ON_REQUEST) {
        changed_comment(current, out);
    } else if (tool == FEEDBACK_TOOL_EDIT_REQUEST) {
        changed_edit(current, out, edits);
    } else if (tool == FEEDBACK_TOOL_WITHDRAW_REQUEST) {
        model_put_text(out, "Withdrawn ");
        model_put_id(out, answered->request);
        put_whole(current, out, ".\n");
    } else {
        changed_move(current, out, entry);
    }
}

static void read_get(const model_case *current, model_text *out) {
    uint32_t total = model_comment_total(current, current->answered->request);
    if (feedback_view_model_find(current, current->answered->request) == NULL) {
        broken(current, out);
    } else if (current->answered->position > (total > 0 ? total : 1)) {
        out->is_error = true;
        model_put_text(out, "comments_from must be an integer from 1 to ");
        feedback_view_model_put_number(out, total > 0 ? total : 1);
        model_put_text(out, "\n");
    } else {
        model_get(current, out);
    }
}

static void read_list(const model_case *current, model_text *out) {
    static model_ids ids;
    const feedback_answered *answered = current->answered;
    if (answered->word > FEEDBACK_WORD_WITHDRAWN || answered->kind > FEEDBACK_KIND_BUG || answered->mine > 1u ||
        (answered->mine == 1u && answered->call.ticket.person == 0)) {
        broken(current, out);
        return;
    }
    model_collect(current, &ids);
    if (answered->position > (ids.count > 0 ? ids.count - 1 : 0)) {
        out->is_error = true;
        model_put_text(out, "offset must be an integer from 0 to ");
        feedback_view_model_put_number(out, ids.count > 0 ? ids.count - 1 : 0);
        model_put_text(out, "\n");
        return;
    }
    model_list(current, out);
}

static void dispatch(const model_case *current, model_text *out) {
    const feedback_answered *answered = current->answered;
    uint16_t tool = answered->call.ticket.tool;
    bool reading = tool == FEEDBACK_TOOL_LIST_REQUESTS || tool == FEEDBACK_TOOL_GET_REQUEST;
    if (answered->outcome == FEEDBACK_OUTCOME_BAD_ARGUMENTS) {
        put_tail(current, out);
    } else if (reading && answered->outcome != FEEDBACK_OUTCOME_READ) {
        broken(current, out);
    } else if (tool == FEEDBACK_TOOL_GET_REQUEST) {
        read_get(current, out);
    } else if (reading) {
        read_list(current, out);
    } else if (answered->outcome == FEEDBACK_OUTCOME_REFUSED) {
        refused(current, out);
    } else if (answered->outcome == FEEDBACK_OUTCOME_CHANGED) {
        changed(current, out);
    } else {
        broken(current, out);
    }
}

void model_reply(const model_case *current, model_text *out) {
    memset(out, 0, sizeof *out);
    if (current->answered->text_bytes != current->tail_bytes || current->answered->call.ticket.tool >= FEEDBACK_TOOL_COUNT) {
        broken(current, out);
        return;
    }
    dispatch(current, out);
}

bool feedback_view_model_matches(const model_text *wanted, const unsigned char *bytes, size_t length, bool is_error) {
    if (wanted->overflow || wanted->is_error != is_error || wanted->length != length) return false;
    return length == 0 || memcmp(wanted->bytes, bytes, length) == 0;
}
