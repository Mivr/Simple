#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

typedef void (*model_run)(const model_scene *scene, const unsigned char *payload);

typedef struct model_row {
    uint16_t kind;
    uint16_t command;
    model_run run;
    bool request;
} model_row;

static void run_add(const model_scene *scene, const unsigned char *payload) {
    pos_request_add event;
    memcpy(&event, payload, sizeof event);
    changes_model_add(scene, &event);
}

static void run_change(const model_scene *scene, const unsigned char *payload) {
    pos_request_change event;
    memcpy(&event, payload, sizeof event);
    model_change(scene, &event);
}

static void run_category_add(const model_scene *scene, const unsigned char *payload) {
    pos_request_category_add event;
    memcpy(&event, payload, sizeof event);
    model_category_add(scene, &event);
}

static void run_category_change(const model_scene *scene, const unsigned char *payload) {
    pos_request_category_change event;
    memcpy(&event, payload, sizeof event);
    model_category_change(scene, &event);
}

static void run_category_discard(const model_scene *scene, const unsigned char *payload) {
    pos_request_category_discard event;
    memcpy(&event, payload, sizeof event);
    model_category_discard(scene, &event);
}

static void run_change_done(const model_scene *scene, const unsigned char *payload) {
    pos_change_done event;
    memcpy(&event, payload, sizeof event);
    model_change_done(scene, &event);
}

static void run_change_refused(const model_scene *scene, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    model_change_refused(scene, &event);
}

static void run_category_done(const model_scene *scene, const unsigned char *payload) {
    pos_category_done event;
    memcpy(&event, payload, sizeof event);
    model_category_done(scene, &event);
}

static void run_category_refused(const model_scene *scene, const unsigned char *payload) {
    pos_failure event;
    memcpy(&event, payload, sizeof event);
    model_category_refused(scene, &event);
}

static void run_name_put(const model_scene *scene, const unsigned char *payload) {
    pos_group event;
    memcpy(&event, payload, sizeof event);
    model_name_put(scene, &event);
}

static void run_listing(const model_scene *scene, const unsigned char *payload) {
    pos_put_category event;
    memcpy(&event, payload, sizeof event);
    model_listing(scene, &event);
}

static void run_complete(const model_scene *scene, const unsigned char *payload) {
    pos_categories_complete event;
    memcpy(&event, payload, sizeof event);
    model_complete(scene, &event);
}

static const model_row model_rows[] = {
    {POS_REQUEST_ADD, POS_COMMAND_REQUEST_ADD, run_add, true},
    {POS_REQUEST_CHANGE, POS_COMMAND_REQUEST_CHANGE, run_change, true},
    {POS_REQUEST_CATEGORY_ADD, POS_COMMAND_REQUEST_CATEGORY_ADD, run_category_add, true},
    {POS_REQUEST_CATEGORY_CHANGE, POS_COMMAND_REQUEST_CATEGORY_CHANGE, run_category_change, true},
    {POS_REQUEST_CATEGORY_DISCARD, POS_COMMAND_REQUEST_CATEGORY_DISCARD, run_category_discard, true},
    {POS_CHANGE_DONE, POS_COMMAND_CHANGE_DONE, run_change_done, false},
    {POS_CHANGE_REFUSED, POS_COMMAND_CHANGE_REFUSED, run_change_refused, false},
    {POS_CATEGORY_DONE, POS_COMMAND_CATEGORY_DONE, run_category_done, false},
    {POS_CATEGORY_REFUSED, POS_COMMAND_CATEGORY_REFUSED, run_category_refused, false},
    {POS_PUT_CATEGORY_NAME, POS_COMMAND_PUT_CATEGORY_NAME, run_name_put, false},
    {POS_PUT_CATEGORY, POS_COMMAND_PUT_CATEGORY, run_listing, false},
    {POS_CATEGORIES_COMPLETE, POS_COMMAND_CATEGORIES_COMPLETE, run_complete, false},
};

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0 || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1 && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1 &&
           call->address.slot <= CALL_SLOT_MAX;
}

void model_expect(uint16_t kind, const unsigned char *payload, const items_menu *menu, model_outputs *out) {
    call_request call;
    model_scene scene = {.menu = menu, .out = out};
    out->count = 0;
    memset(&call, 0, sizeof call);
    for (size_t index = 0; index < sizeof model_rows / sizeof model_rows[0]; index++) {
        if (model_rows[index].kind != kind) continue;
        scene.command = model_rows[index].command;
        if (model_rows[index].request) memcpy(&call, payload, sizeof call);
        scene.call = &call;
        if (model_rows[index].request && !envelope_holds(&call)) return;
        model_rows[index].run(&scene, payload);
    }
}
