#include <stddef.h>

#include "systems/venue/feedback/catalog/feedback_catalog.h"

const declare_tool feedback_rows[] = {
    {.name = "request_feature",
     .title = "Request a feature",
     .description = "Records a request for a new function of this server, in the name of the person calling. The request is "
                    "stored immediately with status idea and gets an id such as R-14; anyone can then follow it with list_requests "
                    "and get_request. Needs a title, one line saying what is wanted (at most 160 bytes of UTF-8), and may "
                    "have a body that explains what the person wants to do and why (at most 4096 bytes). Limits count bytes, "
                    "not characters: a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, most emoji 4. Before adding, "
                    "check with list_requests whether the same request is already there; if so, comment on it with comment_on_request "
                    "instead. For something that does not work as it should, use report_bug.",
     .schema = "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"One line saying "
                    "what is wanted, at most 160 bytes of UTF-8.\"},\"body\":{\"type\":\"string\",\"description\":\"Optional "
                    "details: what the person wants to do and why, at most 4096 bytes of UTF-8. Line breaks are allowed.\"}},\"required\":[\""
                    "title\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "report_bug",
     .title = "Report a bug",
     .description = "Records a report that something on this server does not work as it should, in the name of the person "
                    "calling. The report is stored immediately with status reported and gets an id such as R-15; anyone can "
                    "then follow it with list_requests and get_request. Needs a title, one line saying what is wrong (at most "
                    "160 bytes of UTF-8), and should have a body with what the person did, what happened and what they expected "
                    "(at most 4096 bytes). Limits count bytes, not characters: a Latin letter, digit or space is 1 byte, a "
                    "Cyrillic letter 2, most emoji 4. Before adding, check with list_requests (kind bug) whether the problem "
                    "is already reported; if so, comment on it with comment_on_request instead. For a new function, use request_feature.",
     .schema = "{\"type\":\"object\",\"properties\":{\"title\":{\"type\":\"string\",\"description\":\"One line saying "
                    "what does not work, at most 160 bytes of UTF-8.\"},\"body\":{\"type\":\"string\",\"description\":\"What "
                    "the person did, what happened and what they expected, at most 4096 bytes of UTF-8. Line breaks are allowed.\"}},\"requi"
                    "red\":[\"title\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "list_requests",
     .title = "List requests",
     .description = "Lists feature requests and bug reports, 20 per call, the ones whose status changed most recently first, "
                    "so new and moving requests are at the top. Each line has the id, kind, status and the date it was set, "
                    "the previous status, the marks NEW (created in the last 7 days), MOVED (status changed in the last 7 "
                    "days) and INCOMPLETE (its text was not fully received), the title, the author and creation date, and "
                    "the number of comments. When more requests match, the last line says how many were not shown and which "
                    "offset shows them. Filters: status (a status word, or open for every request not yet implemented or fixed, "
                    "declined, duplicate or withdrawn), kind (feature or bug) and mine (only the calling person's requests). "
                    "Dates are local time. Read-only. Does not show bodies, history or comments: use get_request for one request.",
     .schema = "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"idea\",\"reported\",\"accepte"
                    "d\",\"confirmed\",\"planned\",\"in_progress\",\"implemented\",\"fixed\",\"declined\",\"duplicate\",\"withdrawn\"],\"des"
                    "cription\":\"Only requests in this status; open means not yet implemented or fixed, declined, duplicate "
                    "or withdrawn. Words at the same stage are the same filter: idea = reported, accepted = confirmed, implemented "
                    "= fixed.\"},\"kind\":{\"type\":\"string\",\"enum\":[\"feature\",\"bug\"],\"description\":\"Only feature "
                    "requests or only bug reports.\"},\"mine\":{\"type\":\"boolean\",\"default\":false,\"description\":\"Only "
                    "requests the calling person made.\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"default\":0,\"description\":\"How "
                    "many matching requests to skip, in the order shown; the last line of a result says which offset shows "
                    "the next ones.\"}},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "get_request",
     .title = "Show a request",
     .description = "Shows one feature request or bug report in full: title, kind, status, author, body, the creation and "
                    "the latest 20 status changes and edits in order with who, when and the note, and the comments in order "
                    "with author and time. Shows the newest comments that fit, at most 20; when earlier comments are not shown, "
                    "the last line says how many and which comments_from shows them. Needs the id, for example R-12. Times "
                    "are local time. Read-only.",
     .schema = "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for "
                    "example R-12.\"},\"comments_from\":{\"type\":\"integer\",\"minimum\":1,\"description\":\"The number of "
                    "the newest comment to show (1 is the oldest); the comments before it are shown with it as far as they "
                    "fit. Without it the newest comments are shown. The last line of a result says which value shows earlier "
                    "ones.\"}},\"required\":[\"id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "comment_on_request",
     .title = "Comment on a request",
     .description = "Adds a comment to a feature request or bug report in the name of the person calling: a detail, a question, "
                    "an answer, or that a problem happened again. Anyone signed in may comment on any request in any status. "
                    "The comment is stored immediately and cannot be edited or removed. Needs the id (for example R-12) and "
                    "the text, at most 1024 bytes of UTF-8 (a Latin letter, digit or space is 1 byte, a Cyrillic letter 2, "
                    "most emoji 4); for more, add several comments. Does not change the status: use set_request_status for "
                    "that.",
     .schema = "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for "
                    "example R-12.\"},\"text\":{\"type\":\"string\",\"description\":\"The comment, at most 1024 bytes of UTF-8. "
                    "Line breaks are allowed.\"}},\"required\":[\"id\",\"text\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "edit_request",
     .title = "Edit a request",
     .description = "Replaces the title, the body or both of a request the calling person made, while it is open (not yet "
                    "implemented or fixed, declined, duplicate or withdrawn). The change is immediate and is recorded in the "
                    "request's history; comments stay as they are. Needs the id and at least one of title (at most 160 bytes "
                    "of UTF-8) and body (at most 4096 bytes; an empty body removes it). Also use it to send the text again "
                    "when a request is marked INCOMPLETE. Only the author can edit; anyone else can comment instead.",
     .schema = "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for "
                    "example R-12.\"},\"title\":{\"type\":\"string\",\"description\":\"The new title, at most 160 bytes of "
                    "UTF-8. Leave out to keep the title.\"},\"body\":{\"type\":\"string\",\"description\":\"The new body, "
                    "at most 4096 bytes of UTF-8; an empty string removes the body. Leave out to keep the body.\"}},\"required\":[\"id\"],\""
                    "additionalProperties\":false}",
     .annotations = 0},
    {.name = "withdraw_request",
     .title = "Withdraw a request",
     .description = "Withdraws a request the calling person made and no longer wants: its status becomes withdrawn, recorded "
                    "in its history with who, when and the optional note (at most 48 bytes of UTF-8). Only the author can "
                    "withdraw, and only while the request is open (not yet implemented or fixed, declined or duplicate). The "
                    "change is immediate; the request and its comments stay visible, and the author can reopen it later with "
                    "set_request_status. Needs the id, for example R-12.",
     .schema = "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for "
                    "example R-12.\"},\"note\":{\"type\":\"string\",\"description\":\"Optional reason, at most 48 bytes of "
                    "UTF-8, one line.\"}},\"required\":[\"id\"],\"additionalProperties\":false}",
     .annotations = DECLARE_DESTRUCTIVE},
    {.name = "set_request_status",
     .title = "Set the status of a request",
     .description = "Moves a feature request or bug report to another status, in the name of the person calling; anyone signed "
                    "in may do this. Statuses of a feature: idea, accepted, planned, in_progress, implemented. Of a bug: reported, "
                    "confirmed, planned, in_progress, fixed. For both: declined (will not be done) and duplicate (the same "
                    "as another request, named in duplicate_of). Words at the same stage are interchangeable: idea = reported, "
                    "accepted = confirmed, implemented = fixed. Any status may follow any other. The change is immediate and "
                    "is recorded in the request's history with who, when and the optional note (at most 48 bytes of UTF-8; "
                    "put longer explanations in a comment). A withdrawn request can be reopened only by its author. To withdraw "
                    "a request, use withdraw_request.",
     .schema = "{\"type\":\"object\",\"properties\":{\"id\":{\"type\":\"string\",\"description\":\"The request id, for "
                    "example R-12.\"},\"status\":{\"type\":\"string\",\"enum\":[\"idea\",\"reported\",\"accepted\",\"confirmed\",\"planned\""
                    ",\"in_progress\",\"implemented\",\"fixed\",\"declined\",\"duplicate\"],\"description\":\"The new status.\"},\"duplicate"
                    "_of\":{\"type\":\"string\",\"description\":\"With status duplicate only: the id of the original request, "
                    "for example R-3.\"},\"note\":{\"type\":\"string\",\"description\":\"Optional short note, at most 48 bytes "
                    "of UTF-8, one line; put longer explanations in a comment.\"}},\"required\":[\"id\",\"status\"],\"additionalProperties\""
                    ":false}",
     .annotations = 0},
};

const declare_table feedback_table = {
    .tools = feedback_rows,
    .tool_count = FEEDBACK_TOOLS,
};
