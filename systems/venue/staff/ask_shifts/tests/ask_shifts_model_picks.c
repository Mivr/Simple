#include <stdio.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/tests/ask_shifts_model.h"

enum { ABSENT_WEIGHT = 3 };

typedef struct model_table {
    const model_pick *picks;
    size_t count;
} model_table;

static const char *const member_names[MEMBER_COUNT] = {
    "event_id", "date", "from_date", "to_date", "person", "offset", "position", "slot",
    "start_time", "end_time", "pay_cents", "note", "series_id", "shifts", "id", "name"};

static const char bad_event[] = "event_id must be a UUID such as 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33";
static const char bad_person[] = "person must be a person id or an email";
static const char bad_offset[] = "offset must be an integer, 0 or more";
static const char bad_position[] = "position must be a position name; list_positions shows them";
static const char bad_slot[] = "slot must be an integer from 1 to 255";
static const char bad_pay[] = "pay_cents must be an integer from 0 to 1000000, or null";
static const char bad_note[] = "note must be text of at most 52 bytes without control characters";
static const char bad_lines[] = "shifts must be a list of at most 12 lines";
static const char bad_line[] = "shifts[0] must be an object with position, count, start_offset_min and end_offset_min";
static const char bad_id[] = "id must be an integer from 1 to 32";
static const char bad_name[] =
    "name must be 1 to 24 bytes of text without control characters or a bar, and no space at either end";

static const model_pick event_picks[] = {
    {.json = "\"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33\"", .ident = "6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33"},
    {.json = "\"0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00\"", .ident = "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00"},
    {.json = "\"7E1D2C3B-4A59-4687-9A6B-5C4D3E2F1A10\"", .ident = "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10"},
    {.json = "\"00000000-0000-4000-8000-000000000009\"", .ident = "00000000-0000-4000-8000-000000000009"},
    {.json = "\"e0000000-0000-4000-8000-000000000002\"", .ident = "e0000000-0000-4000-8000-000000000002"},
    {.json = "\"x\"", .text = bad_event},
    {.json = "5", .text = bad_event},
    {.json = "\"6b0f3c1e\"", .text = bad_event},
};

static const model_pick date_picks[] = {
    {.json = "\"2026-12-04\"", .lookup = "2 events on 2026-12-04; give event_id: 6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33 "
                                         "Velvet Friday; 3c2b1a09-8f7e-4d6c-9b5a-4e3d2c1b0a99 Late Lounge",
     .number = 20791},
    {.json = "\"2026-12-06\"", .ident = "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00", .number = 20793},
    {.json = "\"2026-12-11\"", .ident = "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10", .number = 20798},
    {.json = "\"2026-12-02\"", .lookup = "no event on 2026-12-02", .number = 20789},
    {.json = "\"2026-13-01\"", .text = "date must be a date YYYY-MM-DD"},
    {.json = "7", .text = "date must be a date YYYY-MM-DD"},
};

static const model_pick from_picks[] = {
    {.json = "\"2026-12-01\"", .number = 20788}, {.json = "\"2026-12-04\"", .number = 20791},
    {.json = "\"2026-12-31\"", .number = 20818}, {.json = "\"x\"", .text = "from_date must be a date YYYY-MM-DD"},
};

static const model_pick to_picks[] = {
    {.json = "\"2026-12-04\"", .number = 20791}, {.json = "\"2026-12-31\"", .number = 20818},
    {.json = "\"2027-01-01\"", .number = 20819}, {.json = "1", .text = "to_date must be a date YYYY-MM-DD"},
};

static const model_pick person_picks[] = {
    {.json = "1", .number = 1},
    {.json = "2", .number = 2},
    {.json = "5", .number = 5},
    {.json = "4294967295", .number = 4294967295},
    {.json = "\"alex@example.com\"", .number = 1},
    {.json = "\"SAM@EXAMPLE.COM\"", .number = 2},
    {.json = "\"robin@example.com\"", .lookup = "person: no person with the email robin@example.com"},
    {.json = "\"nobody@example.com\"", .lookup = "person: no person with the email nobody@example.com"},
    {.json = "\"alex\"", .text = bad_person},
    {.json = "0", .text = bad_person},
    {.json = "4294967296", .text = bad_person},
    {.json = "true", .text = bad_person},
};

static const model_pick offset_picks[] = {
    {.json = "0"}, {.json = "3", .number = 3}, {.json = "99999999999", .number = UINT32_MAX},
    {.json = "-1", .text = bad_offset}, {.json = "\"1\"", .text = bad_offset}, {.json = "1.5", .text = bad_offset},
};

static const model_pick position_picks[] = {
    {.json = "\"barman\"", .ident = "barman"}, {.json = "\"DJ\"", .ident = "DJ"},
    {.json = "\"door\"", .ident = "door"},     {.json = "\"host\"", .ident = "host"},
    {.json = "\"chef\"", .ident = "chef"},     {.json = "\"\"", .text = bad_position},
    {.json = "3", .text = bad_position},
};

static const model_pick slot_picks[] = {
    {.json = "1", .number = 1}, {.json = "2", .number = 2},         {.json = "3", .number = 3},
    {.json = "255", .number = 255}, {.json = "0", .text = bad_slot}, {.json = "256", .text = bad_slot},
    {.json = "\"1\"", .text = bad_slot},
};

static const model_pick start_picks[] = {
    {.json = "\"20:00\"", .number = 1200}, {.json = "\"04:00\"", .number = 240},
    {.json = "\"11:30\"", .number = 690},  {.json = "\"12:00\"", .number = 720},
    {.json = "\"24:00\"", .text = "start_time must be a local time HH:MM"},
    {.json = "7", .text = "start_time must be a local time HH:MM"},
};

static const model_pick end_picks[] = {
    {.json = "\"06:00\"", .number = 360}, {.json = "\"05:00\"", .number = 300},
    {.json = "\"23:00\"", .number = 1380}, {.json = "\"9:00\"", .text = "end_time must be a local time HH:MM"},
};

static const model_pick pay_picks[] = {
    {.json = "null", .number = SHIFTS_NO_PAY, .null_value = true},
    {.json = "0"},
    {.json = "8000", .number = 8000},
    {.json = "1000000", .number = 1000000},
    {.json = "1000001", .text = bad_pay},
    {.json = "\"5\"", .text = bad_pay},
    {.json = "-1", .text = bad_pay},
};

static const model_pick note_picks[] = {
    {.json = "\"\"", .ident = ""},
    {.json = "\"keys at the bar\"", .ident = "keys at the bar"},
    {.json = "\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"",
     .ident = "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"},
    {.json = "\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"", .text = bad_note},
    {.json = "\"a\\nb\"", .text = bad_note},
};

static const model_pick series_picks[] = {
    {.json = "\"1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f\"", .ident = "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f"},
    {.json = "\"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d\"", .ident = "9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d"},
    {.json = "\"00000000-0000-4000-8000-0000000000aa\"", .ident = "00000000-0000-4000-8000-0000000000aa"},
    {.json = "\"velvet\"", .text = "series_id must be a UUID"},
    {.json = "5", .text = "series_id must be a UUID"},
};

static const model_line door_and_barman[] = {{"door", 2, -60, 30, true, true, true, false},
                                             {"barman", 0, 0, 0, false, false, false, false}};
static const model_line chef_line[] = {{"chef", 0, 0, 0, false, false, false, false}};
static const model_line counted_out[] = {{"dj", 13, 0, 0, true, false, false, false}};
static const model_line counted_none[] = {{"dj", 0, 0, 0, true, false, false, false}};
static const model_line nameless[] = {{NULL, 1, 0, 0, true, false, false, false}};
static const model_line early[] = {{"dj", 0, 1441, 0, false, true, false, false}};
static const model_line late[] = {{"host", 0, 0, -1441, false, false, true, false}};
static const model_line too_many[] = {{"dj", 7, 0, 0, true, false, false, false},
                                      {"door", 6, 0, 0, true, false, false, false}};
static const model_line keyed[] = {{"dj", 0, 0, 0, false, false, false, false},
                                   {"dj", 0, 0, 0, false, false, false, true}};
static const model_line full_set[] = {{"security", 12, -1440, 1440, true, true, true, false}};

static const model_pick shifts_picks[] = {
    {.json = "[]"},
    {.lines = door_and_barman, .line_count = 2},
    {.lines = chef_line, .line_count = 1},
    {.lines = counted_out, .line_count = 1},
    {.lines = counted_none, .line_count = 1},
    {.lines = nameless, .line_count = 1},
    {.lines = early, .line_count = 1},
    {.lines = late, .line_count = 1},
    {.lines = too_many, .line_count = 2},
    {.lines = keyed, .line_count = 2},
    {.lines = full_set, .line_count = 1},
    {.json = "{}", .text = bad_lines},
    {.json = "[\"dj\"]", .text = bad_line},
    {.json = "[1,2,3,4,5,6,7,8,9,10,11,12,13]", .text = bad_lines},
};

static const model_pick id_picks[] = {
    {.json = "1", .number = 1},          {.json = "4", .number = 4},
    {.json = "6", .number = 6},          {.json = "32", .number = 32},
    {.json = "0", .text = bad_id},       {.json = "33", .text = bad_id},
    {.json = "\"1\"", .text = bad_id},
};

static const model_pick name_picks[] = {
    {.json = "\"barman\"", .ident = "barman"},
    {.json = "\"Wardrobe\"", .ident = "Wardrobe"},
    {.json = "\"123456789012345678901234\"", .ident = "123456789012345678901234"},
    {.json = "\"\"", .text = bad_name},
    {.json = "\" x\"", .text = bad_name},
    {.json = "\"bar|man\"", .text = bad_name},
};

static const model_table tables[MEMBER_COUNT] = {
    {event_picks, sizeof event_picks / sizeof event_picks[0]},
    {date_picks, sizeof date_picks / sizeof date_picks[0]},
    {from_picks, sizeof from_picks / sizeof from_picks[0]},
    {to_picks, sizeof to_picks / sizeof to_picks[0]},
    {person_picks, sizeof person_picks / sizeof person_picks[0]},
    {offset_picks, sizeof offset_picks / sizeof offset_picks[0]},
    {position_picks, sizeof position_picks / sizeof position_picks[0]},
    {slot_picks, sizeof slot_picks / sizeof slot_picks[0]},
    {start_picks, sizeof start_picks / sizeof start_picks[0]},
    {end_picks, sizeof end_picks / sizeof end_picks[0]},
    {pay_picks, sizeof pay_picks / sizeof pay_picks[0]},
    {note_picks, sizeof note_picks / sizeof note_picks[0]},
    {series_picks, sizeof series_picks / sizeof series_picks[0]},
    {shifts_picks, sizeof shifts_picks / sizeof shifts_picks[0]},
    {id_picks, sizeof id_picks / sizeof id_picks[0]},
    {name_picks, sizeof name_picks / sizeof name_picks[0]}};

typedef struct model_tool {
    const model_member *members;
    size_t count;
    const char *after;
} model_tool;

static const model_member list_members[] = {MEMBER_EVENT, MEMBER_DATE, MEMBER_FROM, MEMBER_TO, MEMBER_PERSON,
                                            MEMBER_OFFSET};
static const model_member my_members[] = {MEMBER_OFFSET};
static const model_member assign_members[] = {MEMBER_EVENT, MEMBER_DATE,  MEMBER_POSITION, MEMBER_SLOT, MEMBER_PERSON,
                                              MEMBER_START, MEMBER_END, MEMBER_PAY,      MEMBER_NOTE};
static const model_member unassign_members[] = {MEMBER_EVENT, MEMBER_DATE, MEMBER_PERSON, MEMBER_POSITION,
                                                MEMBER_SLOT};
static const model_member add_members[] = {MEMBER_EVENT, MEMBER_DATE, MEMBER_POSITION, MEMBER_PERSON,
                                           MEMBER_START, MEMBER_END,  MEMBER_PAY,      MEMBER_NOTE};
static const model_member remove_members[] = {MEMBER_EVENT, MEMBER_DATE, MEMBER_POSITION, MEMBER_SLOT};
static const model_member list_default_members[] = {MEMBER_SERIES, MEMBER_EVENT, MEMBER_DATE, MEMBER_OFFSET};
static const model_member set_default_members[] = {MEMBER_SERIES, MEMBER_EVENT, MEMBER_DATE, MEMBER_SHIFTS};
static const model_member position_members[] = {MEMBER_ID, MEMBER_NAME, MEMBER_PAY};

static const model_tool tools[] = {
    {list_members, 6, "event_id, date, from_date, to_date, person, offset"},
    {my_members, 1, "offset"},
    {assign_members, 9, "event_id, date, position, slot, person, start_time, end_time, pay_cents, note"},
    {unassign_members, 5, "event_id, date, person, position, slot"},
    {add_members, 8, "event_id, date, position, person, start_time, end_time, pay_cents, note"},
    {remove_members, 4, "event_id, date, position, slot"},
    {list_default_members, 4, "series_id, event_id, date, offset"},
    {set_default_members, 4, "series_id, event_id, date, shifts"},
    {NULL, 0, NULL},
    {position_members, 3, "id, name, pay_cents"}};

const char *model_member_name(model_member member) {
    return member < MEMBER_COUNT ? member_names[member] : "";
}

const char *model_tool_after(uint16_t tool) {
    return tool < sizeof tools / sizeof tools[0] ? tools[tool].after : NULL;
}

void model_choose(model_call *call, uint16_t tool, const uint8_t *selectors, uint8_t shape) {
    const model_tool *chosen = &tools[tool % (sizeof tools / sizeof tools[0])];
    memset(call, 0, sizeof *call);
    call->tool = (uint16_t)(tool % (sizeof tools / sizeof tools[0]));
    call->unknown = (shape & 7u) == 0u;
    call->reversed = (shape & 8u) != 0u;
    call->person = (shape & 0x70u) == 0u ? 0u : 1u;
    for (size_t index = 0; index < chosen->count; index++) {
        const model_table *table = &tables[chosen->members[index]];
        size_t pick = selectors[index] % (table->count + ABSENT_WEIGHT);
        call->chosen[chosen->members[index]] = pick < table->count ? &table->picks[pick] : NULL;
    }
}

typedef struct model_writer {
    char *json;
    size_t capacity;
    size_t used;
    bool first;
} model_writer;

static void put_text(model_writer *writer, const char *text) {
    size_t length = strlen(text);
    if (writer->used >= writer->capacity || length >= writer->capacity - writer->used) {
        writer->used = writer->capacity;
        return;
    }
    memcpy(writer->json + writer->used, text, length + 1u);
    writer->used += length;
}

static void put_field(model_writer *writer, const char *field) {
    if (!writer->first) put_text(writer, ",");
    writer->first = false;
    put_text(writer, field);
}

static void put_number(model_writer *writer, const char *key, int64_t number) {
    char field[48];
    (void)snprintf(field, sizeof field, "\"%s\":%lld", key, (long long)number);
    put_field(writer, field);
}

static void put_line(model_writer *writer, const model_line *line) {
    char field[48];
    writer->first = true;
    put_text(writer, "{");
    if (line->name != NULL) {
        (void)snprintf(field, sizeof field, "\"position\":\"%s\"", line->name);
        put_field(writer, field);
    }
    if (line->counted) put_number(writer, "count", line->count);
    if (line->started) put_number(writer, "start_offset_min", line->start);
    if (line->ended) put_number(writer, "end_offset_min", line->end);
    if (line->extra_key) put_field(writer, "\"shift\":1");
    put_text(writer, "}");
}

static void put_lines(model_writer *writer, const model_pick *pick) {
    put_text(writer, "[");
    for (uint8_t index = 0; index < pick->line_count; index++) {
        if (index > 0u) put_text(writer, ",");
        put_line(writer, &pick->lines[index]);
    }
    put_text(writer, "]");
}

static void put_member(const model_call *call, model_member member, model_writer *writer) {
    const model_pick *pick = call->chosen[member];
    if (pick == NULL) return;
    if (writer->used > 1u) put_text(writer, ",");
    put_text(writer, "\"");
    put_text(writer, member_names[member]);
    put_text(writer, "\":");
    if (pick->lines != NULL) {
        put_lines(writer, pick);
    } else {
        put_text(writer, pick->json);
    }
}

uint32_t model_json(const model_call *call, char *json, size_t capacity) {
    const model_tool *chosen = &tools[call->tool];
    model_writer writer = {json, capacity, 0, true};
    put_text(&writer, "{");
    if (call->unknown) put_text(&writer, "\"zz\":1");
    for (size_t index = 0; index < chosen->count; index++) {
        size_t place = call->reversed ? chosen->count - 1u - index : index;
        put_member(call, chosen->members[place], &writer);
    }
    put_text(&writer, "}");
    return writer.used >= capacity ? 0u : (uint32_t)writer.used;
}
