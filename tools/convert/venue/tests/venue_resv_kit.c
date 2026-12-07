#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "tools/convert/venue/tests/venue_resv_kit.h"

void resv_kit_owner(uint8_t *owner, uint8_t seed) {
    kit_identity(owner, seed);
}

void resv_kit_change_owner(uint8_t *owner, uint32_t change) {
    memset(owner, 0, 16);
    for (uint32_t index = 0; index < 4u; index++) owner[index] = (uint8_t)(change >> (8u * index));
}

void resv_kit_core(old_resv_core_t *core, uint8_t seed, uint8_t texts) {
    memset(core, 0, sizeof *core);
    resv_kit_owner(core->identity, seed);
    kit_identity(core->event, 99);
    memcpy(core->table, "T4", 2);
    core->created_utc = RESV_KIT_CREATED;
    core->updated_utc = RESV_KIT_CREATED + 60;
    core->arrival_min = 1260;
    core->party = 4;
    core->status = 1;
    memcpy(core->lang, "en", 2);
    core->texts = texts;
}

void resv_kit_request(old_resv_request_t *request, uint8_t seed, uint8_t texts) {
    memset(request, 0, sizeof *request);
    resv_kit_owner(request->resv, seed);
    kit_identity(request->event, 99);
    memcpy(request->table, "T9", 2);
    request->at_utc = RESV_KIT_AT;
    request->person = 2;
    request->change = RESV_KIT_CHANGE;
    request->arrival_min = 1200;
    request->kind = 4;
    request->fields = 127;
    request->party = 3;
    request->texts = texts;
    memcpy(request->lang, "bg", 2);
}

void resv_kit_set(uint8_t seed, uint8_t texts) {
    old_resv_core_t core;
    resv_kit_core(&core, seed, texts);
    kit_log(OLD_RESV_SET, 0, &core, sizeof core);
}

void resv_kit_requested(uint32_t corr, uint8_t seed, uint8_t texts) {
    old_resv_request_t request;
    resv_kit_request(&request, seed, texts);
    kit_log(OLD_RESV_REQUESTED, corr, &request, sizeof request);
}

void resv_kit_part_of(uint16_t type, uint32_t corr, const uint8_t *owner, const resv_kit_part *part) {
    textparts_part_t made;
    core_str_t text = {part->text, strlen(part->text)};
    memset(&made, 0, sizeof made);
    if (part->parts > 0) {
        memcpy(made.owner, owner, sizeof made.owner);
        made.field = part->field;
        made.part = part->part;
        made.n_parts = part->parts;
        made.len = (uint8_t)text.len;
        memcpy(made.text, text.ptr, text.len);
        kit_log(type, corr, &made, sizeof made);
        return;
    }
    if (!textparts_make(text, part->part, &made)) return;
    memcpy(made.owner, owner, sizeof made.owner);
    made.field = part->field;
    kit_log(type, corr, &made, sizeof made);
}

void resv_kit_text(uint8_t seed, uint8_t field, const char *text) {
    uint8_t owner[16];
    size_t count = textparts_count((core_str_t){text, strlen(text)});
    resv_kit_owner(owner, seed);
    for (size_t index = 0; index < count; index++) {
        resv_kit_part part = {field, (uint8_t)index, 0, text};
        resv_kit_part_of(OLD_RESV_TEXT_SET, 0, owner, &part);
    }
}

bool resv_kit_converted(void) {
    convert_report report;
    if (kit_convert(&report) != CONVERT_OK) return false;
    return kit_read() > 0;
}

const resv_book *resv_kit_book(void) {
    return convert_venue_kit_state("reservations.book");
}

uint16_t resv_kit_length(int index, uint8_t field) {
    reservations_core core;
    if (index < 0 || field < 1 || field > 5) return UINT16_MAX;
    memcpy(&core, convert_venue_kit_records[index].copy, sizeof core);
    if (field == 1) return core.name_bytes;
    if (field == 2) return core.phone_bytes;
    if (field == 3) return core.email_bytes;
    if (field == 4) return core.notes_bytes;
    return core.reason_bytes;
}
