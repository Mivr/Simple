#include <string.h>

#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

static const uint64_t fnv_basis = 0xcbf29ce484222325u;
static const uint64_t fnv_prime = 0x100000001b3u;

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

bool d1_request_is_change(uint16_t operation) { return operation == D1_OP_CHECK || operation == D1_OP_PUSH; }

static bool page_arg_ok(const uint8_t *arg) {
    d1_arg_page page;
    memcpy(&page, arg, sizeof page);
    return all_zero(page.reserved, sizeof page.reserved);
}

static bool changed_arg_ok(const uint8_t *arg) {
    d1_arg_changed changed;
    memcpy(&changed, arg, sizeof changed);
    return all_zero(changed.reserved, sizeof changed.reserved);
}

static bool missing_arg_ok(const uint8_t *arg) {
    d1_arg_missing missing;
    memcpy(&missing, arg, sizeof missing);
    return all_zero(missing.reserved, sizeof missing.reserved);
}

static bool change_arg_ok(const uint8_t *arg) {
    d1_arg_change change;
    memcpy(&change, arg, sizeof change);
    return all_zero(change.reserved, sizeof change.reserved) && change.kind >= RESERVATIONS_KIND_UPDATE &&
           change.kind <= RESERVATIONS_KIND_BOOK;
}

bool d1_request_go_valid(const outcall_go *event) {
    if (event->service != D1_REQUEST_SERVICE) return false;
    switch (event->operation) {
    case D1_OP_RESV_CHANGED: return changed_arg_ok(event->arg);
    case D1_OP_RESV_MISSING: return missing_arg_ok(event->arg);
    case D1_OP_RESV_ALL:
    case D1_OP_EVENTS:
    case D1_OP_SERIES: return page_arg_ok(event->arg);
    case D1_OP_CHECK:
    case D1_OP_PUSH: return change_arg_ok(event->arg);
    default: return false;
    }
}

uint64_t d1_request_notes_hash(core_str_t notes) {
    uint64_t hash = fnv_basis;
    if (notes.ptr == NULL) return hash;
    for (size_t place = 0; place < notes.len; place++) {
        hash ^= (uint8_t)notes.ptr[place];
        hash *= fnv_prime;
    }
    return hash;
}

core_str_t d1_request_text_of(const outside_venue_outbound *change, uint8_t field) {
    core_str_t text;
    if (field < RESERVATIONS_FIELD_NAME || field > RESERVATIONS_FIELD_REASON) return (core_str_t){"", 0};
    text = change->text[field - 1];
    if (text.ptr == NULL) return (core_str_t){"", 0};
    return text;
}

bool d1_request_change_arg(const outside_venue_outbound *change, uint8_t rounds, d1_arg_change *arg) {
    const outside_venue_request *request;
    if (change == NULL || arg == NULL) return false;
    request = &change->request;
    memset(arg, 0, sizeof *arg);
    arg->change = request->change;
    arg->rounds = rounds;
    arg->kind = request->kind;
    arg->fields = request->fields;
    arg->texts = request->texts;
    memcpy(arg->resv, request->resv, sizeof arg->resv);
    memcpy(arg->table, request->table, sizeof arg->table);
    arg->notes_hash = d1_request_notes_hash(d1_request_text_of(change, RESERVATIONS_FIELD_NOTES));
    arg->arrival_min = request->arrival_min;
    arg->party = request->party;
    return true;
}

bool d1_request_change_of(const outside_venue_venue *venue, const uint8_t *arg, outside_venue_outbound *change) {
    d1_arg_change wanted;
    d1_arg_change made;
    memcpy(&wanted, arg, sizeof wanted);
    if (!outside_venue_outbound_of(venue, wanted.change, change)) return false;
    return d1_request_change_arg(change, wanted.rounds, &made) && memcmp(&made, &wanted, sizeof made) == 0;
}
