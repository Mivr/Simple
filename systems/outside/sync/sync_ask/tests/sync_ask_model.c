#include "systems/outside/sync/sync_ask/tests/sync_ask_model.h"

#include <stdio.h>
#include <string.h>

enum { SHOWN_MAX = 64, NAME_COUNT = 4, ALL_SYSTEMS = 15, STATUS_TOOL = 0, NOW_TOOL = 1 };

enum { OUTCOME_STATUS = 1, OUTCOME_REQUESTED = 2, OUTCOME_BAD = 3 };

const char model_internal_failure[] = "Failed: the sync status is not available.";

static const char *const system_names[NAME_COUNT] = {"pos", "access", "website", "viva"};

const model_piece model_keys[] = {
    {"\"system\"", "system", true},       {"\"x\"", "x", true},
    {"\"force\"", "force", true},         {"\"System\"", "System", true},
    {"\"systems\"", "systems", true},     {"\"\"", "", true},
    {"\"a\\u0001b\\n\"", "a\001b\n", true},
    {"\"\\u0073ystem\"", "system", true},
    {"\"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk\"",
     "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk", true},
    {"\"kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk\\u00e9z\"",
     "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk\xc3\xa9z", true},
};

const size_t model_key_count = sizeof model_keys / sizeof model_keys[0];

const model_piece model_values[] = {
    {"\"pos\"", "pos", true},          {"\"POS\"", "POS", true},          {"\"Access\"", "Access", true},
    {"\"website\"", "website", true},  {"\"W\\u0045BSITE\"", "WEBSITE", true}, {"\"vIvA\"", "vIvA", true},
    {"\"bar\"", "bar", true},          {"\"\"", "", true},                {"\"pos \"", "pos ", true},
    {"\"p\\u00f3s\"", "p\xc3\xb3s", true}, {"\"\\u007f\\u0001\"", "\x7f\x01", true},
    {"\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"",
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", true},
    {"\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\u0434\"",
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\xd0\xb4", true},
    {"3", "", false},                  {"null", "", false},               {"true", "", false},
    {"[\"pos\"]", "", false},          {"{}", "", false},                 {"-1.5e3", "", false},
};

const size_t model_value_count = sizeof model_values / sizeof model_values[0];

void sync_ask_model_json(const model_call *call, char *json, size_t capacity) {
    size_t length = 0;
    snprintf(json, capacity, "{");
    for (uint8_t index = 0; index < call->count; index++) {
        length = strlen(json);
        snprintf(json + length, capacity - length, "%s%s:%s", index > 0u ? "," : "", call->members[index].key->json,
                 call->members[index].value->json);
    }
    length = strlen(json);
    snprintf(json + length, capacity - length, "}");
}

static size_t model_shown(const char *bytes) {
    size_t length = strlen(bytes);
    if (length <= SHOWN_MAX) return length;
    length = SHOWN_MAX;
    while (length > 0u && ((unsigned char)bytes[length] & 0xC0u) == 0x80u) length--;
    return length;
}

static void model_say(model_answer *answer, const char *before, const char *given, const char *after) {
    size_t used = strlen(before);
    size_t shown = model_shown(given);
    memcpy(answer->text, before, used);
    memcpy(answer->text + used, given, shown);
    used += shown;
    snprintf(answer->text + used, sizeof answer->text - used, "%s", after);
    answer->outcome = OUTCOME_BAD;
    answer->systems = 0;
}

static bool model_duplicate(const model_call *call) {
    for (uint8_t first = 0; first < call->count; first++) {
        for (uint8_t second = (uint8_t)(first + 1u); second < call->count; second++) {
            if (strcmp(call->members[first].key->bytes, call->members[second].key->bytes) == 0) return true;
        }
    }
    return false;
}

static bool model_same_ignoring_case(const char *given, const char *name) {
    size_t length = strlen(name);
    if (strlen(given) != length) return false;
    for (size_t index = 0; index < length; index++) {
        char left = given[index] >= 'A' && given[index] <= 'Z' ? (char)(given[index] + 32) : given[index];
        if (left != name[index]) return false;
    }
    return true;
}

static void model_pick(const char *given, model_answer *answer) {
    for (uint8_t index = 0; index < NAME_COUNT; index++) {
        if (!model_same_ignoring_case(given, system_names[index])) continue;
        answer->outcome = OUTCOME_REQUESTED;
        answer->systems = (uint8_t)(1u << index);
        return;
    }
    model_say(answer, "Bad argument system: no outside system is named \"", given,
              "\"; the names are pos, access, website, viva.");
}

static void model_now(const model_call *call, model_answer *answer) {
    const char *given = NULL;
    for (uint8_t index = 0; index < call->count; index++) {
        const model_member *member = &call->members[index];
        if (strcmp(member->key->bytes, "system") != 0) {
            model_say(answer, "Bad argument ", member->key->bytes, ": sync_now takes only system.");
            return;
        }
        if (!member->value->string) {
            model_say(answer, "Bad argument system: it must be a string.", "", "");
            return;
        }
        given = member->value->bytes;
    }
    answer->outcome = OUTCOME_REQUESTED;
    answer->systems = ALL_SYSTEMS;
    if (given != NULL) model_pick(given, answer);
}

void model_answer_of(const model_call *call, model_answer *answer) {
    memset(answer, 0, sizeof *answer);
    if (call->tool > NOW_TOOL || model_duplicate(call)) {
        answer->broken = true;
        answer->outcome = OUTCOME_BAD;
        snprintf(answer->text, sizeof answer->text, "%s", model_internal_failure);
        return;
    }
    if (call->tool == NOW_TOOL) {
        model_now(call, answer);
        return;
    }
    answer->outcome = OUTCOME_STATUS;
    if (call->count > 0u) model_say(answer, "Bad argument ", call->members[0].key->bytes, ": get_sync_status takes no arguments.");
}
