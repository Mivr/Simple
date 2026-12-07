#include <stdio.h>
#include <string.h>

#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_model.h"

typedef struct model_scene {
    const model_call *call;
    const call_request *prefix;
    const requests_book *book;
    model_expect *want;
} model_scene;

static const model_text_rule title_required = {"title", "title must be one line without control characters", 160,
                                               true, true, false, 0};
static const model_text_rule title_optional = {"title", "title must be one line without control characters", 160,
                                               false, true, false, 0};
static const model_text_rule body_rule = {
    "body", "body may contain line breaks and tabs but no other control characters", 4096, false, false, true, 0};
static const model_text_rule text_rule = {
    "text", "text may contain line breaks and tabs but no other control characters", 1024, true, true, true, 0};
static const model_text_rule note_rule = {"note", "note must be one line without control characters", 48, false,
                                          false, false, 0};

static const char *const key_lists[FEEDBACK_TOOLS] = {
    "title and body", "title and body", "status, kind, mine and offset", "id and comments_from",
    "id and text",    "id, title and body", "id and note", "id, status, duplicate_of and note"};

static const char list_status_text[] = "status must be open or one of idea, reported, accepted, confirmed, planned, "
                                       "in_progress, implemented, fixed, declined, duplicate, withdrawn";
static const char set_status_text[] = "status must be one of idea, reported, accepted, confirmed, planned, "
                                      "in_progress, implemented, fixed, declined, duplicate";

static model_value values[2];
static model_value answer_values[2];
static model_verdict verdict_store;
static char keys_text[MODEL_TEXT_CAP];

static model_verdict *begin(const model_scene *scene) {
    memset(&verdict_store, 0, sizeof verdict_store);
    for (size_t index = 0; index < 2u; index++) {
        values[index].length = 0;
        values[index].given = false;
        values[index].long_bytes = scene->call->long_bytes;
    }
    return &verdict_store;
}

static void put_payload(model_expect *want, const void *fixed, uint32_t fixed_bytes, const model_value *parts) {
    memcpy(want->payload, fixed, fixed_bytes);
    want->bytes = fixed_bytes;
    for (size_t index = 0; index < 2u; index++) {
        memcpy(want->payload + want->bytes, parts[index].bytes, parts[index].length);
        want->bytes += (uint32_t)parts[index].length;
    }
}

static void expect_answer(const model_scene *scene, feedback_answered *answered, const char *text) {
    answer_values[0].length = strlen(text) < MODEL_TEXT_CAP ? strlen(text) : MODEL_TEXT_CAP;
    answer_values[1].length = 0;
    memcpy(answer_values[0].bytes, text, answer_values[0].length);
    answered->call = *scene->prefix;
    answered->text_bytes = (uint16_t)answer_values[0].length;
    scene->want->kind = FEEDBACK_ANSWERED;
    put_payload(scene->want, answered, sizeof *answered, answer_values);
}

static void expect_refused(const model_scene *scene, const model_verdict *verdict) {
    feedback_answered answered = {.outcome = FEEDBACK_OUTCOME_BAD_ARGUMENTS};
    expect_answer(scene, &answered, verdict->text);
}

static void check_keys(model_verdict *verdict, const model_call *call) {
    char *text = keys_text;
    if (call->unknown == NULL) return;
    (void)snprintf(text, sizeof keys_text, "unknown argument %s; the arguments are %s", call->unknown_shown,
                   key_lists[call->tool]);
    feedback_ask_model_fail(verdict, text);
}

static bool settled(const model_scene *scene, const model_verdict *verdict, uint32_t request, uint32_t duplicate_of) {
    feedback_answered nobody = {.request = request, .duplicate_of = duplicate_of, .outcome = FEEDBACK_OUTCOME_REFUSED,
                                .reason = FEEDBACK_REJECT_NOBODY};
    if (verdict->failed) {
        expect_refused(scene, verdict);
        return true;
    }
    if (scene->call->person != 0u) return false;
    expect_answer(scene, &nobody, "");
    return true;
}

static void model_create(const model_scene *scene, uint8_t kind) {
    model_verdict *verdict = begin(scene);
    feedback_open request = {.call = *scene->prefix, .kind = kind};
    check_keys(verdict, scene->call);
    feedback_ask_model_text(verdict, scene->call->title, &title_required, &values[0]);
    feedback_ask_model_text(verdict, scene->call->body, &body_rule, &values[1]);
    if (settled(scene, verdict, 0u, 0u)) return;
    request.title_bytes = (uint16_t)values[0].length;
    request.body_bytes = (uint16_t)values[1].length;
    scene->want->kind = FEEDBACK_OPEN;
    put_payload(scene->want, &request, sizeof request, values);
}

static void model_comment(const model_scene *scene) {
    model_verdict *verdict = begin(scene);
    feedback_comment request = {.call = *scene->prefix};
    check_keys(verdict, scene->call);
    request.request = feedback_ask_model_id(verdict, scene->call->request, "id", scene->book);
    feedback_ask_model_text(verdict, scene->call->text, &text_rule, &values[0]);
    if (settled(scene, verdict, request.request, 0u)) return;
    request.text_bytes = (uint16_t)values[0].length;
    scene->want->kind = FEEDBACK_COMMENT;
    put_payload(scene->want, &request, sizeof request, values);
}

static void model_edit(const model_scene *scene) {
    model_verdict *verdict = begin(scene);
    feedback_edit request = {.call = *scene->prefix};
    check_keys(verdict, scene->call);
    request.request = feedback_ask_model_id(verdict, scene->call->request, "id", scene->book);
    feedback_ask_model_text(verdict, scene->call->title, &title_optional, &values[0]);
    feedback_ask_model_text(verdict, scene->call->body, &body_rule, &values[1]);
    if (!verdict->failed && !values[0].given && !values[1].given) feedback_ask_model_fail(verdict, "give title, body or both");
    if (settled(scene, verdict, request.request, 0u)) return;
    request.title_bytes = (uint16_t)values[0].length;
    request.body_bytes = (uint16_t)values[1].length;
    request.edits = (uint8_t)((values[0].given ? 1u : 0u) | (values[1].given ? 2u : 0u));
    scene->want->kind = FEEDBACK_EDIT;
    put_payload(scene->want, &request, sizeof request, values);
}

static void model_withdraw(const model_scene *scene) {
    model_verdict *verdict = begin(scene);
    feedback_set_status request = {.call = *scene->prefix, .status = FEEDBACK_STATUS_WITHDRAWN};
    check_keys(verdict, scene->call);
    request.request = feedback_ask_model_id(verdict, scene->call->request, "id", scene->book);
    feedback_ask_model_text(verdict, scene->call->note, &note_rule, &values[0]);
    if (settled(scene, verdict, request.request, 0u)) return;
    request.note_bytes = (uint16_t)values[0].length;
    scene->want->kind = FEEDBACK_SET_STATUS;
    put_payload(scene->want, &request, sizeof request, values);
}

static uint8_t model_status_word(model_verdict *verdict, const model_pick *pick) {
    if (verdict->failed) return 0;
    if (pick->shape == MODEL_ABSENT) {
        feedback_ask_model_fail(verdict, "status is required");
    } else if (pick->shape != MODEL_GOOD || pick->number == 0u) {
        feedback_ask_model_fail(verdict, set_status_text);
    } else if (pick->number == FEEDBACK_STATUS_WITHDRAWN) {
        feedback_ask_model_fail(verdict, "status withdrawn is set with withdraw_request");
    }
    return verdict->failed ? 0 : (uint8_t)pick->number;
}

static uint32_t model_duplicate(model_verdict *verdict, const model_scene *scene, uint8_t status, uint32_t request) {
    bool given = scene->call->duplicate->shape != MODEL_ABSENT;
    uint32_t original = 0;
    char *text = keys_text;
    if (verdict->failed) return 0;
    if (status == FEEDBACK_STATUS_DUPLICATE && !given) feedback_ask_model_fail(verdict, "duplicate_of is required when status is duplicate");
    if (status != FEEDBACK_STATUS_DUPLICATE && given) feedback_ask_model_fail(verdict, "duplicate_of is allowed only with status duplicate");
    if (!given) return 0;
    original = feedback_ask_model_id(verdict, scene->call->duplicate, "duplicate_of", scene->book);
    if (!verdict->failed && original == request) {
        (void)snprintf(text, sizeof keys_text, "duplicate_of must name another request, not R-%u itself", (unsigned)request);
        feedback_ask_model_fail(verdict, text);
    }
    return original;
}

static void model_status(const model_scene *scene) {
    model_verdict *verdict = begin(scene);
    feedback_set_status request = {.call = *scene->prefix};
    check_keys(verdict, scene->call);
    request.request = feedback_ask_model_id(verdict, scene->call->request, "id", scene->book);
    request.status = model_status_word(verdict, scene->call->word);
    request.duplicate_of = model_duplicate(verdict, scene, request.status, request.request);
    feedback_ask_model_text(verdict, scene->call->note, &note_rule, &values[0]);
    if (settled(scene, verdict, request.request, request.duplicate_of)) return;
    request.note_bytes = (uint16_t)values[0].length;
    scene->want->kind = FEEDBACK_SET_STATUS;
    put_payload(scene->want, &request, sizeof request, values);
}

static void model_list_filters(model_verdict *verdict, const model_call *call, feedback_answered *answered,
                               requests_filter *filter) {
    if (call->word->shape == MODEL_GOOD) {
        answered->word = call->word->extra;
        filter->statuses = (uint16_t)(call->word->number == 0u ? 0x1Eu : 1u << call->word->number);
    } else if (call->word->shape != MODEL_ABSENT) {
        feedback_ask_model_fail(verdict, list_status_text);
    }
    if (!verdict->failed && call->kind->shape == MODEL_GOOD) {
        answered->kind = (uint8_t)call->kind->number;
        filter->kind = (uint8_t)call->kind->number;
    } else if (call->kind->shape != MODEL_ABSENT) {
        feedback_ask_model_fail(verdict, "kind must be feature or bug");
    }
}

static void model_list_mine(model_verdict *verdict, const model_call *call, feedback_answered *answered,
                            requests_filter *filter) {
    if (verdict->failed || call->mine->shape == MODEL_ABSENT) return;
    if (call->mine->shape != MODEL_GOOD) {
        feedback_ask_model_fail(verdict, "mine must be true or false");
    } else if (call->mine->number == 1u && call->person == 0u) {
        feedback_ask_model_fail(verdict, "mine needs a signed-in person");
    } else if (call->mine->number == 1u) {
        answered->mine = 1;
        filter->author = call->person;
    }
}

static void model_list(const model_scene *scene) {
    model_verdict *verdict = begin(scene);
    feedback_answered answered = {.outcome = FEEDBACK_OUTCOME_READ};
    requests_filter filter = {.author = 0};
    model_bounds bounds = {.name = "offset", .low = 0, .high = 0, .fallback = 0};
    size_t total = 0;
    check_keys(verdict, scene->call);
    if (!verdict->failed) model_list_filters(verdict, scene->call, &answered, &filter);
    model_list_mine(verdict, scene->call, &answered, &filter);
    total = verdict->failed ? 0u : feedback_ask_model_matches(scene->book, filter.author, filter.statuses, filter.kind);
    bounds.high = total > 0u ? (int64_t)total - 1 : 0;
    answered.position = (uint32_t)model_range(verdict, scene->call->offset, &bounds);
    if (verdict->failed) {
        expect_refused(scene, verdict);
        return;
    }
    expect_answer(scene, &answered, "");
}

static void model_get(const model_scene *scene) {
    model_verdict *verdict = begin(scene);
    feedback_answered answered = {.outcome = FEEDBACK_OUTCOME_READ};
    model_bounds bounds = {.name = "comments_from", .low = 1, .high = 1, .fallback = 0};
    size_t total = 0;
    check_keys(verdict, scene->call);
    answered.request = feedback_ask_model_id(verdict, scene->call->request, "id", scene->book);
    total = verdict->failed ? 0u : model_comments(scene->book, answered.request);
    bounds.high = total > 0u ? (int64_t)total : 1;
    bounds.fallback = (int64_t)total;
    answered.position = (uint32_t)model_range(verdict, scene->call->from, &bounds);
    if (verdict->failed) {
        expect_refused(scene, verdict);
        return;
    }
    expect_answer(scene, &answered, "");
}

void feedback_ask_model_expect_of(const model_call *call, const call_request *prefix, const requests_book *book,
                     model_expect *want) {
    model_scene scene = {.call = call, .prefix = prefix, .book = book, .want = want};
    memset(want, 0, sizeof *want);
    if (call->tool == FEEDBACK_TOOL_REQUEST_FEATURE) model_create(&scene, FEEDBACK_KIND_FEATURE);
    if (call->tool == FEEDBACK_TOOL_REPORT_BUG) model_create(&scene, FEEDBACK_KIND_BUG);
    if (call->tool == FEEDBACK_TOOL_LIST_REQUESTS) model_list(&scene);
    if (call->tool == FEEDBACK_TOOL_GET_REQUEST) model_get(&scene);
    if (call->tool == FEEDBACK_TOOL_COMMENT_ON_REQUEST) model_comment(&scene);
    if (call->tool == FEEDBACK_TOOL_EDIT_REQUEST) model_edit(&scene);
    if (call->tool == FEEDBACK_TOOL_WITHDRAW_REQUEST) model_withdraw(&scene);
    if (call->tool == FEEDBACK_TOOL_SET_REQUEST_STATUS) model_status(&scene);
}
