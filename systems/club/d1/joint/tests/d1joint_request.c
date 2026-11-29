#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

enum { BOOK_PARTY = 4, BOOK_ARRIVAL = 21 * 60 + 30 };

static int64_t request_time(void) { return dj_site.now_utc > 0 ? dj_site.now_utc : DJ_NOW; }

static bool send_text(uint32_t change, uint8_t field, const char *text) {
    textparts_part_t part;
    core_str_t whole = core_str_from_cstr(text);
    size_t count = textparts_count(whole);
    for (size_t index = 0; index < count; index++) {
        if (!textparts_make(whole, index, &part)) return false;
        club_id_from_u32(part.owner, change);
        part.field = field;
        if (dj_command(RESV_REQUEST_TEXT, &part, sizeof part) != HUB_OK) return false;
    }
    return count > 0;
}

uint32_t dj_request(const resv_request_t *request, const char *const texts[RESV_TEXT_FIELDS]) {
    uint32_t before = dj_resv()->last_change, change;
    if (dj_command(RESV_REQUEST, request, sizeof *request) != HUB_OK || dj_resv()->last_change == before) return 0;
    change = dj_resv()->last_change;
    for (uint8_t field = 1; texts != NULL && field <= RESV_TEXT_FIELDS; field++) {
        const char *text = texts[field - 1];
        if (text != NULL && text[0] != '\0' && !send_text(change, field, text)) return 0;
    }
    return change;
}

static resv_request_t request_for(uint8_t tag, uint8_t kind, uint8_t fields) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    dj_id(DJ_KIND_CLASS_ROW, tag, request.resv);
    request.at_utc = request_time();
    request.kind = kind;
    request.fields = fields;
    return request;
}

uint32_t dj_request_update(uint8_t tag, uint8_t fields, uint8_t party, const char *table, const char *notes) {
    const char *texts[RESV_TEXT_FIELDS] = {NULL, NULL, NULL, notes, NULL};
    resv_request_t request = request_for(tag, RESV_UPDATE, fields);
    if ((fields & RESV_F_PARTY) != 0) request.party = party;
    if ((fields & RESV_F_TABLE) != 0) memcpy(request.table, table, strlen(table));
    if ((fields & RESV_F_NOTES) != 0 && notes != NULL && notes[0] != '\0') request.texts = RESV_T_NOTES;
    return dj_request(&request, texts);
}

uint32_t dj_request_cancel(uint8_t tag, const char *reason) {
    const char *texts[RESV_TEXT_FIELDS] = {NULL, NULL, NULL, NULL, reason};
    resv_request_t request = request_for(tag, RESV_CANCEL, RESV_F_STATUS);
    request.texts = RESV_T_REASON;
    return dj_request(&request, texts);
}

uint32_t dj_request_reinstate(uint8_t tag) {
    resv_request_t request = request_for(tag, RESV_REINSTATE, RESV_F_STATUS);
    return dj_request(&request, NULL);
}

uint32_t dj_request_book(uint8_t event_tag, const char *table, const char *const texts[RESV_TEXT_FIELDS]) {
    resv_request_t request = request_for(0, RESV_BOOK, RESV_F_BOOK);
    memset(request.resv, 0, sizeof request.resv);
    dj_id(DJ_KIND_CLASS_EVENT, event_tag, request.event);
    memcpy(request.table, table, strlen(table));
    request.party = BOOK_PARTY;
    request.arrival_min = BOOK_ARRIVAL;
    memcpy(request.lang, "bg", 2);
    for (uint8_t field = 1; field <= RESV_TEXT_NOTES; field++) {
        if (texts[field - 1] != NULL && texts[field - 1][0] != '\0') {
            request.texts = (uint8_t)(request.texts | 1u << (field - 1));
        }
    }
    return dj_request(&request, texts);
}

uint8_t dj_change_state(uint32_t change) {
    const resv_change_t *entry = resv_change(dj_resv(), change);
    return entry == NULL ? RESV_CHANGE_FREE : entry->state;
}

core_str_t dj_change_reason(uint32_t change) {
    const resv_change_t *entry = resv_change(dj_resv(), change);
    size_t len = 0;
    if (entry == NULL) return (core_str_t){NULL, 0};
    while (len < sizeof entry->reason && entry->reason[len] != '\0') len++;
    return (core_str_t){entry->reason, len};
}
