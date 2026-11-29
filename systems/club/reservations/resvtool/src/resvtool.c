#include "systems/club/reservations/resvtool/src/resvtool_internal.h"

typedef struct {
    char digit[1];
} resvtool_one_digits_t;

typedef struct {
    char digit[2];
} resvtool_two_digits_t;

typedef struct {
    char digit[3];
} resvtool_three_digits_t;

typedef struct {
    char digit[4];
} resvtool_four_digits_t;

enum {
    PARTY_MIN_DIGIT_1 = '0' + RESV_PARTY_MIN % 10,
    PARTY_MAX_DIGIT_1 = '0' + RESV_PARTY_MAX % 10,
    TABLE_DIGIT_10 = '0' + RESV_TABLE_BYTES / 10 % 10,
    TABLE_DIGIT_1 = '0' + RESV_TABLE_BYTES % 10,
    NAME_DIGIT_100 = '0' + RESV_NAME_MAX / 100 % 10,
    NAME_DIGIT_10 = '0' + RESV_NAME_MAX / 10 % 10,
    NAME_DIGIT_1 = '0' + RESV_NAME_MAX % 10,
    PHONE_DIGIT_10 = '0' + RESV_PHONE_MAX / 10 % 10,
    PHONE_DIGIT_1 = '0' + RESV_PHONE_MAX % 10,
    EMAIL_DIGIT_100 = '0' + RESV_EMAIL_MAX / 100 % 10,
    EMAIL_DIGIT_10 = '0' + RESV_EMAIL_MAX / 10 % 10,
    EMAIL_DIGIT_1 = '0' + RESV_EMAIL_MAX % 10,
    NOTES_DIGIT_1000 = '0' + RESV_NOTES_MAX / 1000 % 10,
    NOTES_DIGIT_100 = '0' + RESV_NOTES_MAX / 100 % 10,
    NOTES_DIGIT_10 = '0' + RESV_NOTES_MAX / 10 % 10,
    NOTES_DIGIT_1 = '0' + RESV_NOTES_MAX % 10,
    REASON_DIGIT_100 = '0' + RESV_CANCEL_REASON_MAX / 100 % 10,
    REASON_DIGIT_10 = '0' + RESV_CANCEL_REASON_MAX / 10 % 10,
    REASON_DIGIT_1 = '0' + RESV_CANCEL_REASON_MAX % 10,
    LIST_DIGIT_10 = '0' + RESVTOOL_LIST_CAP / 10 % 10,
    LIST_DIGIT_1 = '0' + RESVTOOL_LIST_CAP % 10,
    HISTORY_DIGIT_10 = '0' + RESVTOOL_HISTORY_CAP / 10 % 10,
    HISTORY_DIGIT_1 = '0' + RESVTOOL_HISTORY_CAP % 10
};

_Static_assert(RESV_PARTY_MIN >= 0 && RESV_PARTY_MIN <= 9, "a limit in prose has 1 digit");
_Static_assert(RESV_PARTY_MAX >= 0 && RESV_PARTY_MAX <= 9, "a limit in prose has 1 digit");
_Static_assert(RESV_TABLE_BYTES >= 10 && RESV_TABLE_BYTES <= 99, "a limit in prose has 2 digits");
_Static_assert(RESV_NAME_MAX >= 100 && RESV_NAME_MAX <= 999, "a limit in prose has 3 digits");
_Static_assert(RESV_PHONE_MAX >= 10 && RESV_PHONE_MAX <= 99, "a limit in prose has 2 digits");
_Static_assert(RESV_EMAIL_MAX >= 100 && RESV_EMAIL_MAX <= 999, "a limit in prose has 3 digits");
_Static_assert(RESV_NOTES_MAX >= 1000 && RESV_NOTES_MAX <= 9999, "a limit in prose has 4 digits");
_Static_assert(RESV_CANCEL_REASON_MAX >= 100 && RESV_CANCEL_REASON_MAX <= 999, "a limit in prose has 3 digits");
_Static_assert(RESVTOOL_LIST_CAP >= 10 && RESVTOOL_LIST_CAP <= 99, "a limit in prose has 2 digits");
_Static_assert(RESVTOOL_HISTORY_CAP >= 10 && RESVTOOL_HISTORY_CAP <= 99, "a limit in prose has 2 digits");

static const struct {
    char words_1[579];
    resvtool_two_digits_t limit_2;
    char words_3[242];
} k_list_description = {
    "Lists the table reservations of one event (event_id) or of every event of one night (date, YYYY-MM-DD, the "
    "local date the night starts). One line per reservation: id, arrival (local time HH:MM), table, party size, "
    "guest name, status (active; cancelled; not booked = a booking made here that the website refused) and sync "
    "mark (in sync; change waiting = a change made here is not yet on the website; last change failed). Shows "
    "reservations as they will be once waiting changes reach the website. Cancelled reservations are left out "
    "unless include_cancelled is true. Shows at most ",
    {{LIST_DIGIT_10, LIST_DIGIT_1}},
    " reservations of one event per call and stops earlier when the answer grows long; the last line then says how "
    "many were not shown and which offset shows them. Times are local. Read-only. Phone, email, notes and history "
    "are in get_reservation."
};

static const struct {
    char words_1[381];
    resvtool_two_digits_t limit_2;
    char words_3[81];
} k_get_description = {
    "Shows one table reservation by reservation_id (UUID): event, table, party size, arrival (local time), status, "
    "guest name, phone, email, language, notes, created/updated/cancelled times (local time), which values are "
    "still waiting to reach the website, the last change seen on the website, and the history of changes requested "
    "here with who asked, when, and the outcome (the newest ",
    {{HISTORY_DIGIT_10, HISTORY_DIGIT_1}},
    "). Read-only. Holds the guest's personal data: show it only to staff who need it."
};

static const struct {
    char words_1[66];
    resvtool_two_digits_t limit_2;
    char words_3[21];
    resvtool_one_digits_t limit_4;
    char words_5[4];
    resvtool_one_digits_t limit_6;
    char words_7[52];
    resvtool_four_digits_t limit_8;
    char words_9[572];
} k_update_description = {
    "Requests a change to one active reservation: table (an id of 1 to ",
    {{TABLE_DIGIT_10, TABLE_DIGIT_1}},
    " bytes), party_size (",
    {{PARTY_MIN_DIGIT_1}},
    " to ",
    {{PARTY_MAX_DIGIT_1}},
    "), arrival (local time HH:MM) and/or notes (at most ",
    {{NOTES_DIGIT_1000, NOTES_DIGIT_100, NOTES_DIGIT_10, NOTES_DIGIT_1}},
    " bytes; an empty string removes them). Give reservation_id and at least one of these. Checked here first: the "
    "party size, the arrival time, and that the table is not taken by another active reservation of the same "
    "event; a refusal starts with \"Refused:\". The change then waits until it is written to the website's "
    "reservation system; the answer shows the reservation as it will be, marked change waiting. Rules only the "
    "website can check come back later as a failed change in get_reservation. Does not move a reservation to "
    "another event and does not change guest details."
};

static const struct {
    char words_1[173];
    resvtool_two_digits_t limit_2;
    char words_3[72];
    resvtool_one_digits_t limit_4;
    char words_5[11];
    resvtool_one_digits_t limit_6;
    char words_7[189];
    resvtool_four_digits_t limit_8;
    char words_9[100];
} k_update_schema = {
    "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The reservation, "
    "as a UUID.\"},\"table\":{\"type\":\"string\",\"description\":\"The new table id, 1 to ",
    {{TABLE_DIGIT_10, TABLE_DIGIT_1}},
    " bytes, for example booth-1.\"},\"party_size\":{\"type\":\"integer\",\"minimum\":",
    {{PARTY_MIN_DIGIT_1}},
    ",\"maximum\":",
    {{PARTY_MAX_DIGIT_1}},
    ",\"description\":\"The new number of guests.\"},\"arrival\":{\"type\":\"string\",\"description\":\"The new "
    "arrival time, local, HH:MM.\"},\"notes\":{\"type\":\"string\",\"description\":\"New staff notes, at most ",
    {{NOTES_DIGIT_1000, NOTES_DIGIT_100, NOTES_DIGIT_10, NOTES_DIGIT_1}},
    " bytes; an empty string removes them.\"}},\"required\":[\"reservation_id\"],\"additionalProperties\":false}"
};

static const struct {
    char words_1[100];
    resvtool_three_digits_t limit_2;
    char words_3[230];
} k_cancel_description = {
    "Requests the cancellation of one active reservation, with a reason kept on the record (reason, 1 to ",
    {{REASON_DIGIT_100, REASON_DIGIT_10, REASON_DIGIT_1}},
    " bytes, for example \"Guest called to cancel\"). The table is free here at once; the cancellation then waits "
    "until it is written to the website's reservation system. A refusal starts with \"Refused:\". Undo with "
    "reinstate_reservation."
};

static const struct {
    char words_1[177];
    resvtool_three_digits_t limit_2;
    char words_3[79];
} k_cancel_schema = {
    "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The reservation, "
    "as a UUID.\"},\"reason\":{\"type\":\"string\",\"description\":\"Why it is cancelled, 1 to ",
    {{REASON_DIGIT_100, REASON_DIGIT_10, REASON_DIGIT_1}},
    " bytes.\"}},\"required\":[\"reservation_id\",\"reason\"],\"additionalProperties\":false}"
};

static const struct {
    char words_1[178];
    resvtool_two_digits_t limit_2;
    char words_3[21];
    resvtool_one_digits_t limit_4;
    char words_5[4];
    resvtool_one_digits_t limit_6;
    char words_7[51];
    resvtool_three_digits_t limit_8;
    char words_9[24];
    resvtool_two_digits_t limit_10;
    char words_11[24];
    resvtool_three_digits_t limit_12;
    char words_13[24];
    resvtool_four_digits_t limit_14;
    char words_15[436];
} k_book_description = {
    "Requests a new table reservation for a guest who contacted the club, for example by phone. Needs the event "
    "(event_id, or date when that night has exactly one event), table (1 to ",
    {{TABLE_DIGIT_10, TABLE_DIGIT_1}},
    " bytes), party_size (",
    {{PARTY_MIN_DIGIT_1}},
    " to ",
    {{PARTY_MAX_DIGIT_1}},
    "), arrival (local time HH:MM) and guest_name (1 to ",
    {{NAME_DIGIT_100, NAME_DIGIT_10, NAME_DIGIT_1}},
    " bytes); phone (at most ",
    {{PHONE_DIGIT_10, PHONE_DIGIT_1}},
    " bytes), email (at most ",
    {{EMAIL_DIGIT_100, EMAIL_DIGIT_10, EMAIL_DIGIT_1}},
    " bytes), notes (at most ",
    {{NOTES_DIGIT_1000, NOTES_DIGIT_100, NOTES_DIGIT_10, NOTES_DIGIT_1}},
    " bytes) and language (two letters, default en) are optional. Checked here first: the party size, the arrival "
    "time, that the event is in the calendar and has not ended, and that the table is not taken by another active "
    "reservation of the event; a refusal starts with \"Refused:\". The booking gets its reservation id at once and "
    "then waits until it is written to the website's reservation system; the answer shows it marked change waiting."
};

static const struct {
    char words_1[244];
    resvtool_two_digits_t limit_2;
    char words_3[72];
    resvtool_one_digits_t limit_4;
    char words_5[11];
    resvtool_one_digits_t limit_6;
    char words_7[142];
    resvtool_three_digits_t limit_8;
    char words_9[58];
    resvtool_two_digits_t limit_10;
    char words_11[58];
    resvtool_three_digits_t limit_12;
    char words_13[71];
    resvtool_four_digits_t limit_14;
    char words_15[180];
} k_book_schema = {
    "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"The event, as a "
    "UUID.\"},\"date\":{\"type\":\"string\",\"description\":\"The night, YYYY-MM-DD, when it has one "
    "event.\"},\"table\":{\"type\":\"string\",\"description\":\"The table id, 1 to ",
    {{TABLE_DIGIT_10, TABLE_DIGIT_1}},
    " bytes, for example booth-1.\"},\"party_size\":{\"type\":\"integer\",\"minimum\":",
    {{PARTY_MIN_DIGIT_1}},
    ",\"maximum\":",
    {{PARTY_MAX_DIGIT_1}},
    "},\"arrival\":{\"type\":\"string\",\"description\":\"Arrival time, local, "
    "HH:MM.\"},\"guest_name\":{\"type\":\"string\",\"description\":\"The guest's name, 1 to ",
    {{NAME_DIGIT_100, NAME_DIGIT_10, NAME_DIGIT_1}},
    " bytes.\"},\"phone\":{\"type\":\"string\",\"description\":\"At most ",
    {{PHONE_DIGIT_10, PHONE_DIGIT_1}},
    " bytes.\"},\"email\":{\"type\":\"string\",\"description\":\"At most ",
    {{EMAIL_DIGIT_100, EMAIL_DIGIT_10, EMAIL_DIGIT_1}},
    " bytes.\"},\"notes\":{\"type\":\"string\",\"description\":\"Staff notes, at most ",
    {{NOTES_DIGIT_1000, NOTES_DIGIT_100, NOTES_DIGIT_10, NOTES_DIGIT_1}},
    " bytes.\"},\"language\":{\"type\":\"string\",\"default\":\"en\",\"description\":\"Two lowercase "
    "letters.\"}},\"required\":[\"table\",\"party_size\",\"arrival\",\"guest_name\"],\"additionalProperties\":false"
    "}"
};

static const char k_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"event_id\":{\"type\":\"string\",\"description\":\"The event, as a "
    "UUID.\"},\"date\":{\"type\":\"string\",\"description\":\"A night as YYYY-MM-DD, the local date the night "
    "starts.\"},\"include_cancelled\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Also list cancelled "
    "reservations.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"How many "
    "reservations to skip, in the order shown; the last line of a result says which offset shows the next "
    "ones.\"}},\"additionalProperties\":false}";

static const char k_id_schema[] =
    "{\"type\":\"object\",\"properties\":{\"reservation_id\":{\"type\":\"string\",\"description\":\"The "
    "reservation, as a UUID.\"}},\"required\":[\"reservation_id\"],\"additionalProperties\":false}";

static const char k_reinstate_description[] =
    "Requests that one cancelled reservation becomes active again, with the same event, table, party size and "
    "arrival. Refused when that table is now taken by another active reservation of the event; a refusal starts "
    "with \"Refused:\". The change waits until it is written to the website's reservation system.";

static const mcp_tool_t resvtool_tools[RESVTOOL_N_TOOLS] = {
    [RESVTOOL_LIST] = {{"list_reservations", sizeof "list_reservations" - 1},
                       {"List table reservations", sizeof "List table reservations" - 1},
                       {(const char *)&k_list_description, sizeof k_list_description},
                       {k_list_schema, sizeof k_list_schema - 1},
                       resvtool_list_reservations,
                       MCP_TOOL_READ_ONLY},
    [RESVTOOL_GET] = {{"get_reservation", sizeof "get_reservation" - 1},
                      {"Show a table reservation", sizeof "Show a table reservation" - 1},
                      {(const char *)&k_get_description, sizeof k_get_description},
                      {k_id_schema, sizeof k_id_schema - 1},
                      resvtool_get_reservation,
                      MCP_TOOL_READ_ONLY},
    [RESVTOOL_UPDATE] = {{"update_reservation", sizeof "update_reservation" - 1},
                         {"Change a table reservation", sizeof "Change a table reservation" - 1},
                         {(const char *)&k_update_description, sizeof k_update_description},
                         {(const char *)&k_update_schema, sizeof k_update_schema},
                         resvtool_update_reservation,
                         0},
    [RESVTOOL_CANCEL] = {{"cancel_reservation", sizeof "cancel_reservation" - 1},
                         {"Cancel a table reservation", sizeof "Cancel a table reservation" - 1},
                         {(const char *)&k_cancel_description, sizeof k_cancel_description},
                         {(const char *)&k_cancel_schema, sizeof k_cancel_schema},
                         resvtool_cancel_reservation,
                         MCP_TOOL_DESTRUCTIVE},
    [RESVTOOL_REINSTATE] = {{"reinstate_reservation", sizeof "reinstate_reservation" - 1},
                            {"Reinstate a table reservation", sizeof "Reinstate a table reservation" - 1},
                            {k_reinstate_description, sizeof k_reinstate_description - 1},
                            {k_id_schema, sizeof k_id_schema - 1},
                            resvtool_reinstate_reservation,
                            0},
    [RESVTOOL_BOOK] = {{"book_reservation", sizeof "book_reservation" - 1},
                       {"Book a table", sizeof "Book a table" - 1},
                       {(const char *)&k_book_description, sizeof k_book_description},
                       {(const char *)&k_book_schema, sizeof k_book_schema},
                       resvtool_book_reservation,
                       0},
};

static bool resvtool_bind(void *ctx, const club_env_t *env) {
    resvtool_ctx_t *bound = ctx;
    if (bound == NULL || env == NULL || env->call == NULL || env->slices.slice == NULL || env->sink.submit == NULL) {
        return false;
    }
    bound->env = *env;
    return true;
}

const club_toolset_t resvtool_toolset = {
    .name = "reservations",
    .tools = resvtool_tools,
    .n_tools = RESVTOOL_N_TOOLS,
    .ctx_bytes = sizeof(resvtool_ctx_t),
    .bind = resvtool_bind,
};
