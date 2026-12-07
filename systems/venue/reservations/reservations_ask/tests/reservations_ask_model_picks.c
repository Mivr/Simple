#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_model.h"

static const char bad_event[] = "event_id: expected a UUID such as 6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f";
static const char no_event[] = "event_id: no event with this id";
static const char bad_date[] = "date: expected YYYY-MM-DD";
static const char bad_resv[] = "reservation_id: expected a UUID such as 2b7e1516-28ae-4d2a-9f15-88094f3c4a01";
static const char bad_flag[] = "include_cancelled: expected true or false";
static const char bad_offset[] = "offset: expected an integer of 0 or more";
static const char bad_table[] = "table: 1 to 16 bytes";
static const char bad_party[] = "party_size: an integer from 2 to 6";
static const char bad_arrival[] = "arrival: expected HH:MM from 00:00 to 23:59";
static const char bad_notes[] = "notes: at most 1024 bytes";
static const char bad_reason[] = "reason: 1 to 128 bytes";
static const char bad_name[] = "guest_name: 1 to 128 bytes";
static const char bad_phone[] = "phone: at most 32 bytes";
static const char bad_email[] = "email: at most 128 bytes";
static const char bad_language[] = "language: two lowercase letters such as en";

static const model_pick event_picks[] = {
    {.json = NULL},
    {.json = "\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e5f\"", .number = 0x5f},
    {.json = "\"6F1C2D3E-4A5B-4C6D-8E7F-0A1B2C3D4E60\"", .number = 0x60},
    {.json = "\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e71\"", .lookup = no_event, .number = 0x71},
    {.json = "\"6f1c2d3e-4a5b-4c6d-8e7f-0a1b2c3d4e62\"", .lookup = no_event, .number = 0x62},
    {.json = "\"x\"", .text = bad_event},
    {.json = "5", .text = bad_event},
    {.json = "null", .text = bad_event},
};

static const model_pick date_picks[] = {
    {.json = NULL},
    {.json = "\"2026-12-05\"", .lookup = "date: 2026-12-05 has 2 events; give event_id", .number = 20792},
    {.json = "\"2026-12-12\"", .number = 20799},
    {.json = "\"2026-12-20\"", .lookup = "date: no event on 2026-12-20", .number = 20807},
    {.json = "\"2026-13-01\"", .text = bad_date},
    {.json = "7", .text = bad_date},
    {.json = "\"2200-01-01\"", .text = bad_date},
};

static const model_pick flag_picks[] = {
    {.json = NULL},           {.json = "true", .number = 1}, {.json = "false"},
    {.json = "1", .text = bad_flag}, {.json = "\"yes\"", .text = bad_flag}, {.json = "null", .text = bad_flag},
};

static const model_pick offset_picks[] = {
    {.json = NULL},  {.json = "0"},  {.json = "1", .number = 1}, {.json = "2", .number = 2},
    {.json = "3", .number = 3},      {.json = "70", .number = 70},
    {.json = "9223372036854775807", .number = INT64_MAX},
    {.json = "-1", .text = bad_offset}, {.json = "\"3\"", .text = bad_offset}, {.json = "1.5", .text = bad_offset},
};

static const model_pick resv_picks[] = {
    {.json = NULL, .text = bad_resv},
    {.json = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\"", .number = 1},
    {.json = "\"2b7e1516-28ae-4d2a-9f15-88094f3c4a99\"", .text = "reservation_id: no reservation with this id"},
    {.json = "\"x\"", .text = bad_resv},
    {.json = "5", .text = bad_resv},
};

static const model_pick table_optional[] = {
    {.json = NULL}, {.json = "\"b\""}, {.repeat = 16}, {.repeat = 17, .text = bad_table},
    {.json = "\"\"", .text = bad_table}, {.json = "7", .text = bad_table},
};

static const model_pick table_required[] = {
    {.json = NULL, .text = bad_table}, {.json = "\"b\""}, {.repeat = 16}, {.repeat = 17, .text = bad_table},
    {.json = "\"\"", .text = bad_table},
};

static const model_pick party_optional[] = {
    {.json = NULL},
    {.json = "2", .number = 2},
    {.json = "6", .number = 6},
    {.json = "1", .number = 1, .late = RESERVATIONS_REJECT_BAD_PARTY},
    {.json = "7", .number = 7, .late = RESERVATIONS_REJECT_BAD_PARTY},
    {.json = "9223372036854775807", .number = INT64_MAX, .late = RESERVATIONS_REJECT_BAD_PARTY},
    {.json = "-9223372036854775808", .number = INT64_MIN, .late = RESERVATIONS_REJECT_BAD_PARTY},
    {.json = "\"4\"", .text = bad_party},
    {.json = "4.5", .text = bad_party},
    {.json = "true", .text = bad_party},
};

static const model_pick party_required[] = {
    {.json = NULL, .text = bad_party},
    {.json = "3", .number = 3},
    {.json = "255", .number = 255, .late = RESERVATIONS_REJECT_BAD_PARTY},
    {.json = "0", .number = 0, .late = RESERVATIONS_REJECT_BAD_PARTY},
    {.json = "9223372036854775808", .text = bad_party},
};

static const model_pick arrival_optional[] = {
    {.json = NULL},
    {.json = "\"00:00\""},
    {.json = "\"23:59\"", .number = 1439},
    {.json = "\"24:00\"", .number = 1440, .late = RESERVATIONS_REJECT_BAD_ARRIVAL},
    {.json = "\"99:59\"", .number = 5999, .late = RESERVATIONS_REJECT_BAD_ARRIVAL},
    {.json = "\"7:30\"", .text = bad_arrival},
    {.json = "\"12:60\"", .text = bad_arrival},
    {.json = "1230", .text = bad_arrival},
};

static const model_pick arrival_required[] = {
    {.json = NULL, .text = bad_arrival},
    {.json = "\"23:15\"", .number = 1395},
    {.json = "\"30:00\"", .number = 1800, .late = RESERVATIONS_REJECT_BAD_ARRIVAL},
    {.json = "null", .text = bad_arrival},
};

static const model_pick notes_picks[] = {
    {.json = NULL}, {.json = "\"\""}, {.json = "\"Late\""}, {.repeat = 1024}, {.repeat = 1025, .text = bad_notes},
    {.json = "null", .text = bad_notes},
};

static const model_pick reason_picks[] = {
    {.json = NULL, .text = bad_reason}, {.json = "\"r\""}, {.repeat = 128}, {.repeat = 129, .text = bad_reason},
    {.json = "\"\"", .text = bad_reason}, {.json = "3", .text = bad_reason},
};

static const model_pick name_picks[] = {
    {.json = NULL, .text = bad_name}, {.json = "\"C\""}, {.repeat = 128}, {.repeat = 129, .text = bad_name},
    {.json = "\"\"", .text = bad_name},
};

static const model_pick phone_picks[] = {
    {.json = NULL}, {.json = "\"\""}, {.json = "\"+0\""}, {.repeat = 32}, {.repeat = 33, .text = bad_phone},
};

static const model_pick email_picks[] = {
    {.json = NULL}, {.json = "\"\""}, {.repeat = 128}, {.repeat = 129, .text = bad_email}, {.json = "5", .text = bad_email},
};

static const model_pick language_picks[] = {
    {.json = NULL}, {.json = "\"bg\""}, {.json = "\"EN\"", .text = bad_language}, {.json = "7", .text = bad_language},
    {.json = "\"eng\"", .text = bad_language},
};

static const model_member list_members[] = {
    {"event_id", event_picks, sizeof event_picks / sizeof event_picks[0]},
    {"date", date_picks, sizeof date_picks / sizeof date_picks[0]},
    {"include_cancelled", flag_picks, sizeof flag_picks / sizeof flag_picks[0]},
    {"offset", offset_picks, sizeof offset_picks / sizeof offset_picks[0]},
};

static const model_member get_members[] = {
    {"reservation_id", resv_picks, sizeof resv_picks / sizeof resv_picks[0]},
};

static const model_member update_members[] = {
    {"reservation_id", resv_picks, sizeof resv_picks / sizeof resv_picks[0]},
    {"table", table_optional, sizeof table_optional / sizeof table_optional[0]},
    {"party_size", party_optional, sizeof party_optional / sizeof party_optional[0]},
    {"arrival", arrival_optional, sizeof arrival_optional / sizeof arrival_optional[0]},
    {"notes", notes_picks, sizeof notes_picks / sizeof notes_picks[0]},
};

static const model_member cancel_members[] = {
    {"reservation_id", resv_picks, sizeof resv_picks / sizeof resv_picks[0]},
    {"reason", reason_picks, sizeof reason_picks / sizeof reason_picks[0]},
};

static const model_member book_members[] = {
    {"event_id", event_picks, sizeof event_picks / sizeof event_picks[0]},
    {"date", date_picks, sizeof date_picks / sizeof date_picks[0]},
    {"table", table_required, sizeof table_required / sizeof table_required[0]},
    {"party_size", party_required, sizeof party_required / sizeof party_required[0]},
    {"arrival", arrival_required, sizeof arrival_required / sizeof arrival_required[0]},
    {"guest_name", name_picks, sizeof name_picks / sizeof name_picks[0]},
    {"phone", phone_picks, sizeof phone_picks / sizeof phone_picks[0]},
    {"email", email_picks, sizeof email_picks / sizeof email_picks[0]},
    {"notes", notes_picks, sizeof notes_picks / sizeof notes_picks[0]},
    {"language", language_picks, sizeof language_picks / sizeof language_picks[0]},
};

typedef struct model_tool {
    const model_member *members;
    size_t count;
} model_tool;

static const model_tool model_tools[RESERVATIONS_TOOL_COUNT] = {
    {list_members, sizeof list_members / sizeof list_members[0]},
    {get_members, sizeof get_members / sizeof get_members[0]},
    {update_members, sizeof update_members / sizeof update_members[0]},
    {cancel_members, sizeof cancel_members / sizeof cancel_members[0]},
    {get_members, sizeof get_members / sizeof get_members[0]},
    {book_members, sizeof book_members / sizeof book_members[0]},
};

void reserve_ask_model_choose(model_call *call, uint16_t tool, const uint8_t *selectors, uint8_t shape) {
    const model_tool *chosen = &model_tools[tool % RESERVATIONS_TOOL_COUNT];
    call->tool = (uint16_t)(tool % RESERVATIONS_TOOL_COUNT);
    call->members = chosen->members;
    call->member_count = chosen->count;
    call->unknown_at = (uint8_t)(shape % 3u);
    call->reversed = (shape & 4u) != 0u;
    for (size_t index = 0; index < chosen->count; index++) {
        call->chosen[index] = &chosen->members[index].picks[selectors[index] % chosen->members[index].count];
    }
}
