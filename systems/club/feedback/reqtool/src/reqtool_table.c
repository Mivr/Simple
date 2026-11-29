#include "systems/club/feedback/reqtool/src/reqtool_internal.h"

typedef struct {
    char digit[1];
} reqtool_one_digit_t;

typedef struct {
    char digit[2];
} reqtool_two_digits_t;

typedef struct {
    char digit[3];
} reqtool_three_digits_t;

typedef struct {
    char digit[4];
} reqtool_four_digits_t;

enum {
    TITLE_DIGIT_100 = '0' + REQUESTS_TITLE_MAX / 100 % 10,
    TITLE_DIGIT_10 = '0' + REQUESTS_TITLE_MAX / 10 % 10,
    TITLE_DIGIT_1 = '0' + REQUESTS_TITLE_MAX % 10,
    BODY_DIGIT_1000 = '0' + REQUESTS_BODY_MAX / 1000 % 10,
    BODY_DIGIT_100 = '0' + REQUESTS_BODY_MAX / 100 % 10,
    BODY_DIGIT_10 = '0' + REQUESTS_BODY_MAX / 10 % 10,
    BODY_DIGIT_1 = '0' + REQUESTS_BODY_MAX % 10,
    COMMENT_DIGIT_1000 = '0' + REQUESTS_COMMENT_MAX / 1000 % 10,
    COMMENT_DIGIT_100 = '0' + REQUESTS_COMMENT_MAX / 100 % 10,
    COMMENT_DIGIT_10 = '0' + REQUESTS_COMMENT_MAX / 10 % 10,
    COMMENT_DIGIT_1 = '0' + REQUESTS_COMMENT_MAX % 10,
    NOTE_DIGIT_10 = '0' + REQUESTS_NOTE_MAX / 10 % 10,
    NOTE_DIGIT_1 = '0' + REQUESTS_NOTE_MAX % 10,
    PAGE_DIGIT_10 = '0' + REQTOOL_PAGE / 10 % 10,
    PAGE_DIGIT_1 = '0' + REQTOOL_PAGE % 10,
    DAYS_DIGIT_1 = '0' + REQTOOL_RECENT_DAYS % 10,
    SHOWN_DIGIT_10 = '0' + REQTOOL_COMMENTS_PAGE / 10 % 10,
    SHOWN_DIGIT_1 = '0' + REQTOOL_COMMENTS_PAGE % 10,
    CHANGES_DIGIT_10 = '0' + REQTOOL_CHANGES_SHOWN / 10 % 10,
    CHANGES_DIGIT_1 = '0' + REQTOOL_CHANGES_SHOWN % 10
};

_Static_assert(REQUESTS_TITLE_MAX >= 100 && REQUESTS_TITLE_MAX <= 999, "a limit in prose has 3 digits");
_Static_assert(REQUESTS_BODY_MAX >= 1000 && REQUESTS_BODY_MAX <= 9999, "a limit in prose has 4 digits");
_Static_assert(REQUESTS_COMMENT_MAX >= 1000 && REQUESTS_COMMENT_MAX <= 9999, "a limit in prose has 4 digits");
_Static_assert(REQUESTS_NOTE_MAX >= 10 && REQUESTS_NOTE_MAX <= 99, "a limit in prose has 2 digits");
_Static_assert(REQTOOL_PAGE >= 10 && REQTOOL_PAGE <= 99, "a limit in prose has 2 digits");
_Static_assert(REQTOOL_RECENT_DAYS >= 1 && REQTOOL_RECENT_DAYS <= 9, "a limit in prose has 1 digit");
_Static_assert(REQTOOL_COMMENTS_PAGE >= 10 && REQTOOL_COMMENTS_PAGE <= 99, "a limit in prose has 2 digits");
_Static_assert(REQTOOL_CHANGES_SHOWN >= 10 && REQTOOL_CHANGES_SHOWN <= 99, "a limit in prose has 2 digits");

static const struct {
    char words_1[285];
    reqtool_three_digits_t title_limit;
    char words_2[97];
    reqtool_four_digits_t body_limit;
    char words_3[321];
} k_feature_description = {
    "Records a request for a new function of this server, in the name of the person calling. The request is stored "
    "immediately with status idea and gets an id such as R-14; anyone can then follow it with list_requests and "
    "get_request. Needs a title, one line saying what is wanted (at most ",
    {{TITLE_DIGIT_100, TITLE_DIGIT_10, TITLE_DIGIT_1}},
    " bytes of UTF-8), and may have a body that explains what the person wants to do and why (at most ",
    {{BODY_DIGIT_1000, BODY_DIGIT_100, BODY_DIGIT_10, BODY_DIGIT_1}},
    " bytes). Limits count bytes, not characters: a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, "
    "most emoji 4. Before adding, check with list_requests whether the same request is already there; if so, comment "
    "on it with comment_on_request instead. For something that does not work as it should, use report_bug."
};

static const struct {
    char words_1[111];
    reqtool_three_digits_t title_limit;
    char words_2[121];
    reqtool_four_digits_t body_limit;
    char words_3[95];
} k_feature_schema = {
    "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"One line saying what is "
    "wanted, at most ",
    {{TITLE_DIGIT_100, TITLE_DIGIT_10, TITLE_DIGIT_1}},
    " bytes of UTF-8.\"},\"body\":{\"type\":\"string\",\"description\":\"Optional details: what the person wants to "
    "do and why, at most ",
    {{BODY_DIGIT_1000, BODY_DIGIT_100, BODY_DIGIT_10, BODY_DIGIT_1}},
    " bytes of UTF-8. Line breaks are allowed.\"}},\"required\":[\"title\"],\"additionalProperties\":false}"
};

static const struct {
    char words_1[309];
    reqtool_three_digits_t title_limit;
    char words_2[113];
    reqtool_four_digits_t body_limit;
    char words_3[308];
} k_bug_description = {
    "Records a report that something on this server does not work as it should, in the name of the person calling. "
    "The report is stored immediately with status reported and gets an id such as R-15; anyone can then follow it "
    "with list_requests and get_request. Needs a title, one line saying what is wrong (at most ",
    {{TITLE_DIGIT_100, TITLE_DIGIT_10, TITLE_DIGIT_1}},
    " bytes of UTF-8), and should have a body with what the person did, what happened and what they expected (at "
    "most ",
    {{BODY_DIGIT_1000, BODY_DIGIT_100, BODY_DIGIT_10, BODY_DIGIT_1}},
    " bytes). Limits count bytes, not characters: a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, "
    "most emoji 4. Before adding, check with list_requests (kind bug) whether the problem is already reported; if so,"
    " comment on it with comment_on_request instead. For a new function, use request_feature."
};

static const struct {
    char words_1[115];
    reqtool_three_digits_t title_limit;
    char words_2[125];
    reqtool_four_digits_t body_limit;
    char words_3[95];
} k_bug_schema = {
    "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"One line saying what does "
    "not work, at most ",
    {{TITLE_DIGIT_100, TITLE_DIGIT_10, TITLE_DIGIT_1}},
    " bytes of UTF-8.\"},\"body\":{\"type\":\"string\",\"description\":\"What the person did, what happened and what "
    "they expected, at most ",
    {{BODY_DIGIT_1000, BODY_DIGIT_100, BODY_DIGIT_10, BODY_DIGIT_1}},
    " bytes of UTF-8. Line breaks are allowed.\"}},\"required\":[\"title\"],\"additionalProperties\":false}"
};

static const struct {
    char words_1[40];
    reqtool_two_digits_t page_limit;
    char words_2[221];
    reqtool_one_digit_t days_limit;
    char words_3[42];
    reqtool_one_digit_t days_limit_2;
    char words_4[524];
} k_list_description = {
    "Lists feature requests and bug reports, ",
    {{PAGE_DIGIT_10, PAGE_DIGIT_1}},
    " per call, the ones whose status changed most recently first, so new and moving requests are at the top. Each "
    "line has the id, kind, status and the date it was set, the previous status, the marks NEW (created in the last ",
    {{DAYS_DIGIT_1}},
    " days), MOVED (status changed in the last ",
    {{DAYS_DIGIT_1}},
    " days) and INCOMPLETE (its text was not fully received), the title, the author and creation date, and the "
    "number of comments. When more requests match, the last line says how many were not shown and which offset shows "
    "them. Filters: status (a status word, or open for every request not yet implemented or fixed, declined, "
    "duplicate or withdrawn), kind (feature or bug) and mine (only the calling person's requests). Dates are local "
    "time. Read-only. Does not show bodies, history or comments: use get_request for one request."
};

static const char k_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"idea\",\"reported\","
    "\"accepted\",\"confirmed\",\"planned\",\"in_progress\",\"implemented\",\"fixed\",\"declined\",\"duplicate\","
    "\"withdrawn\"],\"description\":\"Only requests in this status; open means not yet implemented or fixed, "
    "declined, duplicate or withdrawn. Words at the same stage are the same filter: idea = reported, accepted = "
    "confirmed, implemented = fixed.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"feature\",\"bug\"],"
    "\"description\":\"Only feature requests or only bug reports.\"},\"mine\":{\"type\":\"boolean\","
    "\"default\":false,\"description\":\"Only requests the calling person made.\"},\"offset\":{\"type\":\"integer\","
    "\"minimum\":0,\"default\":0,\"description\":\"How many matching requests to skip, in the order shown; the last "
    "line of a result says which offset shows the next ones.\"}},\"additionalProperties\":false}";

static const struct {
    char words_1[112];
    reqtool_two_digits_t changes_limit;
    char words_2[156];
    reqtool_two_digits_t shown_limit;
    char words_3[167];
} k_get_description = {
    "Shows one feature request or bug report in full: title, kind, status, author, body, the creation and the latest ",
    {{CHANGES_DIGIT_10, CHANGES_DIGIT_1}},
    " status changes and edits in order with who, when and the note, and the comments in order with author and time. "
    "Shows the newest comments that fit, at most ",
    {{SHOWN_DIGIT_10, SHOWN_DIGIT_1}},
    "; when earlier comments are not shown, the last line says how many and which comments_from shows them. Needs "
    "the id, for example R-12. Times are local time. Read-only."
};

static const char k_get_schema[] =
    "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for example "
    "R-12.\"},\"comments_from\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The number of the newest "
    "comment to show (1 is the oldest); the comments before it are shown with it as far as they fit. Without it the "
    "newest comments are shown. The last line of a result says which value shows earlier ones.\"}},"
    "\"required\":[\"id\"],\"additionalProperties\":false}";

static const struct {
    char words_1[332];
    reqtool_four_digits_t comment_limit;
    char words_2[187];
} k_comment_description = {
    "Adds a comment to a feature request or bug report in the name of the person calling: a detail, a question, an "
    "answer, or that a problem happened again. Anyone signed in may comment on any request in any status. The "
    "comment is stored immediately and cannot be edited or removed. Needs the id (for example R-12) and the text, at "
    "most ",
    {{COMMENT_DIGIT_1000, COMMENT_DIGIT_100, COMMENT_DIGIT_10, COMMENT_DIGIT_1}},
    " bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4); for more, add "
    "several comments. Does not change the status: use set_request_status for that."
};

static const struct {
    char words_1[164];
    reqtool_four_digits_t comment_limit;
    char words_2[99];
} k_comment_schema = {
    "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for example "
    "R-12.\"},\"text\":{\"type\":\"string\",\"description\":\"The comment, at most ",
    {{COMMENT_DIGIT_1000, COMMENT_DIGIT_100, COMMENT_DIGIT_10, COMMENT_DIGIT_1}},
    " bytes of UTF-8. Line breaks are allowed.\"}},\"required\":[\"id\",\"text\"],\"additionalProperties\":false}"
};

static const struct {
    char words_1[299];
    reqtool_three_digits_t title_limit;
    char words_2[35];
    reqtool_four_digits_t body_limit;
    char words_3[165];
} k_edit_description = {
    "Replaces the title, the body or both of a request the calling person made, while it is open (not yet "
    "implemented or fixed, declined, duplicate or withdrawn). The change is immediate and is recorded in the "
    "request's history; comments stay as they are. Needs the id and at least one of title (at most ",
    {{TITLE_DIGIT_100, TITLE_DIGIT_10, TITLE_DIGIT_1}},
    " bytes of UTF-8) and body (at most ",
    {{BODY_DIGIT_1000, BODY_DIGIT_100, BODY_DIGIT_10, BODY_DIGIT_1}},
    " bytes; an empty body removes it). Also use it to send the text again when a request is marked INCOMPLETE. Only "
    "the author can edit; anyone else can comment instead."
};

static const struct {
    char words_1[167];
    reqtool_three_digits_t title_limit;
    char words_2[109];
    reqtool_four_digits_t body_limit;
    char words_3[129];
} k_edit_schema = {
    "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for example "
    "R-12.\"},\"title\":{\"type\":\"string\",\"description\":\"The new title, at most ",
    {{TITLE_DIGIT_100, TITLE_DIGIT_10, TITLE_DIGIT_1}},
    " bytes of UTF-8. Leave out to keep the title.\"},\"body\":{\"type\":\"string\",\"description\":\"The new body, "
    "at most ",
    {{BODY_DIGIT_1000, BODY_DIGIT_100, BODY_DIGIT_10, BODY_DIGIT_1}},
    " bytes of UTF-8; an empty string removes the body. Leave out to keep the body.\"}},\"required\":[\"id\"],"
    "\"additionalProperties\":false}"
};

static const struct {
    char words_1[165];
    reqtool_two_digits_t note_limit;
    char words_2[297];
} k_withdraw_description = {
    "Withdraws a request the calling person made and no longer wants: its status becomes withdrawn, recorded in its "
    "history with who, when and the optional note (at most ",
    {{NOTE_DIGIT_10, NOTE_DIGIT_1}},
    " bytes of UTF-8). Only the author can withdraw, and only while the request is open (not yet implemented or "
    "fixed, declined or duplicate). The change is immediate; the request and its comments stay visible, and the "
    "author can reopen it later with set_request_status. Needs the id, for example R-12."
};

static const struct {
    char words_1[168];
    reqtool_two_digits_t note_limit;
    char words_2[77];
} k_withdraw_schema = {
    "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for example "
    "R-12.\"},\"note\":{\"type\":\"string\",\"description\":\"Optional reason, at most ",
    {{NOTE_DIGIT_10, NOTE_DIGIT_1}},
    " bytes of UTF-8, one line.\"}},\"required\":[\"id\"],\"additionalProperties\":false}"
};

static const struct {
    char words_1[611];
    reqtool_two_digits_t note_limit;
    char words_2[156];
} k_status_description = {
    "Moves a feature request or bug report to another status, in the name of the person calling; anyone signed in "
    "may do this. Statuses of a feature: idea, accepted, planned, in_progress, implemented. Of a bug: reported, "
    "confirmed, planned, in_progress, fixed. For both: declined (will not be done) and duplicate (the same as "
    "another request, named in duplicate_of). Words at the same stage are interchangeable: idea = reported, accepted "
    "= confirmed, implemented = fixed. Any status may follow any other. The change is immediate and is recorded in "
    "the request's history with who, when and the optional note (at most ",
    {{NOTE_DIGIT_10, NOTE_DIGIT_1}},
    " bytes of UTF-8; put longer explanations in a comment). A withdrawn request can be reopened only by its author. "
    "To withdraw a request, use withdraw_request."
};

static const struct {
    char words_1[476];
    reqtool_two_digits_t note_limit;
    char words_2[124];
} k_status_schema = {
    "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for example "
    "R-12.\"},\"status\":{\"type\":\"string\",\"enum\":[\"idea\",\"reported\",\"accepted\",\"confirmed\",\"planned\","
    "\"in_progress\",\"implemented\",\"fixed\",\"declined\",\"duplicate\"],\"description\":\"The new status.\"},"
    "\"duplicate_of\":{\"type\":\"string\",\"description\":\"With status duplicate only: the id of the original "
    "request, for example R-3.\"},\"note\":{\"type\":\"string\",\"description\":\"Optional short note, at most ",
    {{NOTE_DIGIT_10, NOTE_DIGIT_1}},
    " bytes of UTF-8, one line; put longer explanations in a comment.\"}},\"required\":[\"id\",\"status\"],"
    "\"additionalProperties\":false}"
};
static const mcp_tool_t reqtool_tools[REQTOOL_N_TOOLS] = {
    [REQTOOL_REQUEST_FEATURE] = {{"request_feature", sizeof "request_feature" - 1},
                                 {"Request a feature", sizeof "Request a feature" - 1},
                                 {(const char *)&k_feature_description, sizeof k_feature_description},
                                 {(const char *)&k_feature_schema, sizeof k_feature_schema},
                                 reqtool_request_feature,
                                 0},
    [REQTOOL_REPORT_BUG] = {{"report_bug", sizeof "report_bug" - 1},
                            {"Report a bug", sizeof "Report a bug" - 1},
                            {(const char *)&k_bug_description, sizeof k_bug_description},
                            {(const char *)&k_bug_schema, sizeof k_bug_schema},
                            reqtool_report_bug,
                            0},
    [REQTOOL_LIST_REQUESTS] = {{"list_requests", sizeof "list_requests" - 1},
                               {"List requests", sizeof "List requests" - 1},
                               {(const char *)&k_list_description, sizeof k_list_description},
                               {k_list_schema, sizeof k_list_schema - 1},
                               reqtool_list_requests,
                               MCP_TOOL_READ_ONLY},
    [REQTOOL_GET_REQUEST] = {{"get_request", sizeof "get_request" - 1},
                             {"Show a request", sizeof "Show a request" - 1},
                             {(const char *)&k_get_description, sizeof k_get_description},
                             {k_get_schema, sizeof k_get_schema - 1},
                             reqtool_get_request,
                             MCP_TOOL_READ_ONLY},
    [REQTOOL_COMMENT_ON_REQUEST] = {{"comment_on_request", sizeof "comment_on_request" - 1},
                                    {"Comment on a request", sizeof "Comment on a request" - 1},
                                    {(const char *)&k_comment_description, sizeof k_comment_description},
                                    {(const char *)&k_comment_schema, sizeof k_comment_schema},
                                    reqtool_comment_on_request,
                                    0},
    [REQTOOL_EDIT_REQUEST] = {{"edit_request", sizeof "edit_request" - 1},
                              {"Edit a request", sizeof "Edit a request" - 1},
                              {(const char *)&k_edit_description, sizeof k_edit_description},
                              {(const char *)&k_edit_schema, sizeof k_edit_schema},
                              reqtool_edit_request,
                              0},
    [REQTOOL_WITHDRAW_REQUEST] = {{"withdraw_request", sizeof "withdraw_request" - 1},
                                  {"Withdraw a request", sizeof "Withdraw a request" - 1},
                                  {(const char *)&k_withdraw_description, sizeof k_withdraw_description},
                                  {(const char *)&k_withdraw_schema, sizeof k_withdraw_schema},
                                  reqtool_withdraw_request,
                                  MCP_TOOL_DESTRUCTIVE},
    [REQTOOL_SET_REQUEST_STATUS] = {{"set_request_status", sizeof "set_request_status" - 1},
                                    {"Set the status of a request", sizeof "Set the status of a request" - 1},
                                    {(const char *)&k_status_description, sizeof k_status_description},
                                    {(const char *)&k_status_schema, sizeof k_status_schema},
                                    reqtool_set_request_status,
                                    0},
};

static bool reqtool_bind(void *ctx, const club_env_t *env) {
    reqtool_ctx_t *bound = ctx;
    if (bound == NULL || env == NULL || env->call == NULL) return false;
    bound->env = *env;
    bound->requests = club_slice(env, REQUESTS_SLICE_LIST);
    bound->bodies = club_slice(env, REQUESTS_SLICE_BODIES);
    bound->comments = club_slice(env, REQUESTS_SLICE_COMMENTS);
    bound->history = club_slice(env, REQUESTS_SLICE_HISTORY);
    bound->people = club_slice(env, CLUB_SLICE_PEOPLE);
    return bound->requests != NULL && bound->bodies != NULL && bound->comments != NULL && bound->history != NULL &&
           bound->people != NULL;
}

const club_toolset_t reqtool_toolset = {
    .name = "reqtool",
    .tools = reqtool_tools,
    .n_tools = REQTOOL_N_TOOLS,
    .ctx_bytes = sizeof(reqtool_ctx_t),
    .bind = reqtool_bind,
};
