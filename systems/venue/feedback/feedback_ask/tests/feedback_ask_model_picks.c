#include <stdio.h>
#include <string.h>

#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_model.h"

enum { TEXT_PICKS = 13, ID_PICKS = 14, RANGE_PICKS = 14, BOOL_PICKS = 6, WORD_PICKS = 18, KIND_PICKS = 6 };
enum { DUPLICATE_PICKS = 8, PEOPLE = 5, UNKNOWNS = 3, LENGTHS = 9 };

static const model_pick text_picks[TEXT_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "\"Card reader\"", .value = "Card reader", .shape = MODEL_GOOD},
    {.json = "\" \\t Card\\r reader \\r\\n\"", .value = "Card reader", .shape = MODEL_GOOD},
    {.json = "7", .shape = MODEL_WRONG},
    {.json = "null", .shape = MODEL_WRONG},
    {.json = "\"a\\tb\"", .value = "a\tb", .shape = MODEL_BAD_LINE},
    {.json = "\"a\\nb\"", .value = "a\nb", .shape = MODEL_BAD_LINE},
    {.json = "\"a\\u0001\"", .shape = MODEL_BAD},
    {.json = "\" \\r\\n \"", .value = "", .shape = MODEL_EMPTY},
    {.json = "\"Опашка на бара\"", .value = "Опашка на бара", .shape = MODEL_GOOD},
    {.shape = MODEL_LONG},
    {.json = "\"x\\u007fy\"", .shape = MODEL_BAD},
    {.json = "\"\\r\\n  First line\\r\\nsecond\\r\\n\\n \"", .value = "First line\nsecond", .shape = MODEL_BAD_LINE},
};

static const model_pick id_picks[ID_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "1", .number = 1, .shape = MODEL_GOOD},
    {.json = "\"R-1\"", .number = 1, .shape = MODEL_GOOD},
    {.json = "\" r-2 \"", .number = 2, .shape = MODEL_GOOD},
    {.json = "\"R-0\"", .shape = MODEL_BAD},
    {.json = "true", .shape = MODEL_WRONG},
    {.json = "4294967295", .number = 4294967295u, .shape = MODEL_GOOD},
    {.json = "\"R-00003\"", .number = 3, .shape = MODEL_GOOD},
    {.json = "3", .number = 3, .shape = MODEL_GOOD},
    {.json = "\"7\"", .number = 7, .shape = MODEL_GOOD},
    {.json = "-1", .shape = MODEL_BAD},
    {.json = "1.5", .shape = MODEL_BAD},
    {.json = "\"R 1\"", .shape = MODEL_BAD},
    {.json = "2", .number = 2, .shape = MODEL_GOOD},
};

static const model_pick range_picks[RANGE_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "0", .integer = 0, .shape = MODEL_GOOD},
    {.json = "1", .integer = 1, .shape = MODEL_GOOD},
    {.json = "2", .integer = 2, .shape = MODEL_GOOD},
    {.json = "5", .integer = 5, .shape = MODEL_GOOD},
    {.json = "25", .integer = 25, .shape = MODEL_GOOD},
    {.json = "-1", .integer = -1, .shape = MODEL_GOOD},
    {.json = "\"1\"", .shape = MODEL_WRONG},
    {.json = "0.5", .shape = MODEL_WRONG},
    {.json = "-0", .integer = 0, .shape = MODEL_GOOD},
    {.json = "1023", .integer = 1023, .shape = MODEL_GOOD},
    {.json = "null", .shape = MODEL_WRONG},
    {.json = "9223372036854775807", .integer = INT64_MAX, .shape = MODEL_GOOD},
    {.json = "3", .integer = 3, .shape = MODEL_GOOD},
};

static const model_pick bool_picks[BOOL_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "true", .number = 1, .shape = MODEL_GOOD},
    {.json = "false", .number = 0, .shape = MODEL_GOOD},
    {.json = "\"yes\"", .shape = MODEL_WRONG},
    {.json = "null", .shape = MODEL_WRONG},
    {.json = "1", .shape = MODEL_WRONG},
};

static const model_pick word_picks[WORD_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "\"open\"", .number = 0, .extra = 1, .shape = MODEL_GOOD},
    {.json = "\"idea\"", .number = 1, .extra = 2, .shape = MODEL_GOOD},
    {.json = "\"Reported\"", .number = 1, .extra = 3, .shape = MODEL_GOOD},
    {.json = "\"ACCEPTED\"", .number = 2, .extra = 4, .shape = MODEL_GOOD},
    {.json = "\"confirmed\"", .number = 2, .extra = 5, .shape = MODEL_GOOD},
    {.json = "\"planned\"", .number = 3, .extra = 6, .shape = MODEL_GOOD},
    {.json = "\"IN PROGRESS\"", .number = 4, .extra = 7, .shape = MODEL_GOOD},
    {.json = "\"in-progress\"", .number = 4, .extra = 7, .shape = MODEL_GOOD},
    {.json = "\"implemented\"", .number = 5, .extra = 8, .shape = MODEL_GOOD},
    {.json = "\"Fixed\"", .number = 5, .extra = 9, .shape = MODEL_GOOD},
    {.json = "\"declined\"", .number = 6, .extra = 10, .shape = MODEL_GOOD},
    {.json = "\"duplicate\"", .number = 7, .extra = 11, .shape = MODEL_GOOD},
    {.json = "\"withdrawn\"", .number = 8, .extra = 12, .shape = MODEL_GOOD},
    {.json = "\"done\"", .shape = MODEL_BAD},
    {.json = "3", .shape = MODEL_WRONG},
    {.json = "\" planned\"", .shape = MODEL_BAD},
    {.json = "\"in__progress\"", .shape = MODEL_BAD},
};

static const model_pick kind_picks[KIND_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "\"feature\"", .number = 1, .shape = MODEL_GOOD},
    {.json = "\"Bug\"", .number = 2, .shape = MODEL_GOOD},
    {.json = "\"wish\"", .shape = MODEL_BAD},
    {.json = "[]", .shape = MODEL_WRONG},
    {.json = "\"FEATURE\"", .number = 1, .shape = MODEL_GOOD},
};

static const model_pick duplicate_picks[DUPLICATE_PICKS] = {
    {.shape = MODEL_ABSENT},
    {.json = "1", .number = 1, .shape = MODEL_GOOD},
    {.json = "\"R-2\"", .number = 2, .shape = MODEL_GOOD},
    {.json = "3", .number = 3, .shape = MODEL_GOOD},
    {.json = "\"x\"", .shape = MODEL_BAD},
    {.json = "null", .shape = MODEL_WRONG},
    {.json = "4294967295", .number = 4294967295u, .shape = MODEL_GOOD},
    {.json = "\"R-1\"", .number = 1, .shape = MODEL_GOOD},
};

static const uint32_t people[PEOPLE] = {0, 1, 2, 3, UINT32_MAX};
static const char *const unknown_keys[UNKNOWNS] = {NULL, "zz", "a\\u0001b"};
static const char *const unknown_shown[UNKNOWNS] = {NULL, "zz", "a?b"};
static const uint32_t lengths[LENGTHS] = {1, 48, 49, 160, 161, 1024, 1025, 4096, 4097};

void feedback_ask_model_choose(model_call *call, uint16_t tool, const uint8_t selectors[MODEL_SELECTORS]) {
    memset(call, 0, sizeof *call);
    call->tool = (uint16_t)(tool % FEEDBACK_TOOLS);
    call->person = people[selectors[0] % PEOPLE];
    call->unknown = unknown_keys[selectors[1] % UNKNOWNS];
    call->unknown_shown = unknown_shown[selectors[1] % UNKNOWNS];
    call->title = &text_picks[selectors[2] % TEXT_PICKS];
    call->body = &text_picks[selectors[3] % TEXT_PICKS];
    call->text = &text_picks[selectors[4] % TEXT_PICKS];
    call->note = &text_picks[selectors[5] % TEXT_PICKS];
    call->request = &id_picks[selectors[6] % ID_PICKS];
    call->duplicate = &duplicate_picks[selectors[7] % DUPLICATE_PICKS];
    call->word = &word_picks[selectors[8] % WORD_PICKS];
    call->kind = &kind_picks[selectors[9] % KIND_PICKS];
    call->mine = &bool_picks[selectors[10] % BOOL_PICKS];
    call->offset = &range_picks[selectors[11] % RANGE_PICKS];
    call->from = &range_picks[selectors[12] % RANGE_PICKS];
    call->long_bytes = lengths[selectors[13] % LENGTHS];
}

typedef struct model_writer {
    char *json;
    size_t capacity;
    size_t used;
    uint32_t long_bytes;
    bool first;
    uint8_t reserved[3];
} model_writer;

static void put(model_writer *writer, const char *piece) {
    size_t length = strlen(piece);
    if (writer->used + length + 1u > writer->capacity) return;
    memcpy(writer->json + writer->used, piece, length);
    writer->used += length;
    writer->json[writer->used] = '\0';
}

static void put_long(model_writer *writer) {
    put(writer, "\"");
    for (uint32_t index = 0; index < writer->long_bytes; index++) put(writer, "x");
    put(writer, "\"");
}

static void member(model_writer *writer, const char *key, const model_pick *pick) {
    if (pick->shape == MODEL_ABSENT) return;
    put(writer, writer->first ? "\"" : ",\"");
    writer->first = false;
    put(writer, key);
    put(writer, "\":");
    if (pick->shape == MODEL_LONG) put_long(writer);
    else put(writer, pick->json);
}

static void unknown_member(model_writer *writer, const char *key) {
    static const model_pick one = {.json = "1", .shape = MODEL_GOOD};
    if (key != NULL) member(writer, key, &one);
}

enum { SLOT_ID, SLOT_TITLE, SLOT_BODY, SLOT_WORD, SLOT_KIND, SLOT_MINE, SLOT_OFFSET, SLOT_FROM, SLOT_TEXT };
enum { SLOT_DUPLICATE = 9, SLOT_NOTE = 10, SLOT_COUNT = 11, SLOT_END = 0xFF, MEMBERS_MAX = 5 };

static const uint8_t members_of[FEEDBACK_TOOLS][MEMBERS_MAX] = {
    {SLOT_TITLE, SLOT_BODY, SLOT_END},
    {SLOT_TITLE, SLOT_BODY, SLOT_END},
    {SLOT_WORD, SLOT_KIND, SLOT_MINE, SLOT_OFFSET, SLOT_END},
    {SLOT_ID, SLOT_FROM, SLOT_END},
    {SLOT_ID, SLOT_TEXT, SLOT_END},
    {SLOT_ID, SLOT_TITLE, SLOT_BODY, SLOT_END},
    {SLOT_ID, SLOT_NOTE, SLOT_END},
    {SLOT_ID, SLOT_WORD, SLOT_DUPLICATE, SLOT_NOTE, SLOT_END},
};

static const char *const slot_keys[SLOT_COUNT] = {"id",     "title",         "body", "status",       "kind", "mine",
                                                  "offset", "comments_from", "text", "duplicate_of", "note"};

static void tool_members(model_writer *writer, const model_call *call) {
    const model_pick *const picks[SLOT_COUNT] = {call->request,     call->title, call->body, call->word,
                                                 call->kind,   call->mine,  call->offset, call->from,
                                                 call->text,   call->duplicate, call->note};
    for (size_t index = 0; index < MEMBERS_MAX; index++) {
        uint8_t slot = members_of[call->tool][index];
        if (slot >= SLOT_COUNT) return;
        member(writer, slot_keys[slot], picks[slot]);
    }
}

uint32_t feedback_ask_model_json(const model_call *call, char *json, size_t capacity) {
    model_writer writer = {.json = json, .capacity = capacity, .used = 0, .long_bytes = call->long_bytes,
                           .first = true};
    json[0] = '\0';
    put(&writer, "{");
    if (call->person % 2u == 0u) unknown_member(&writer, call->unknown);
    tool_members(&writer, call);
    if (call->person % 2u != 0u) unknown_member(&writer, call->unknown);
    put(&writer, "}");
    return (uint32_t)writer.used;
}
