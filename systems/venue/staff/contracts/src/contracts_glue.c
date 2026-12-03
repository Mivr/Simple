#include <stddef.h>
#include <string.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

static void contracts_thunk_put(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                ev_out *out) {
    staff_put_contract event;
    memcpy(&event, payload, sizeof event);
    contracts_on_put(view, head, &event, out);
}

static void contracts_thunk_put_role(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    staff_put_role event;
    memcpy(&event, payload, sizeof event);
    contracts_on_put_role(view, head, &event, out);
}

static void contracts_thunk_approve(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    staff_approve event;
    memcpy(&event, payload, sizeof event);
    contracts_on_approve(view, head, &event, out);
}

static void contracts_book_thunk_contract_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_contract event;
    memcpy(&event, payload, sizeof event);
    contracts_book_on_contract_set(state, head, &event);
}

static void contracts_book_thunk_role_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_role event;
    memcpy(&event, payload, sizeof event);
    contracts_book_on_role_set(state, head, &event);
}

static void contracts_book_thunk_approved(void *state, const ev_head *head, const unsigned char *payload) {
    staff_approval event;
    memcpy(&event, payload, sizeof event);
    contracts_book_on_approved(state, head, &event);
}

static void contracts_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    staff_contract_refusal event;
    memcpy(&event, payload, sizeof event);
    contracts_book_on_rejected(state, head, &event);
}

static void contracts_book_thunk_planned_set(void *state, const ev_head *head, const unsigned char *payload) {
    staff_planned event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    contracts_book_on_planned_set(state, head, &event, tail);
}

static const ev_emit contracts_put_emits[] = {
    {.kind = STAFF_CONTRACTS_CONTRACT_SET, .most = 1, .entry = &staff_contracts_contract_set_entry},
    {.kind = STAFF_CONTRACTS_REJECTED, .most = 1, .entry = &staff_contracts_rejected_entry},
    {.kind = STAFF_ANSWERED_RECORDS, .most = 1, .entry = &staff_answered_records_entry},
};

static const ev_emit contracts_put_role_emits[] = {
    {.kind = STAFF_CONTRACTS_ROLE_SET, .most = 1, .entry = &staff_contracts_role_set_entry},
    {.kind = STAFF_CONTRACTS_REJECTED, .most = 1, .entry = &staff_contracts_rejected_entry},
    {.kind = STAFF_ANSWERED_RECORDS, .most = 1, .entry = &staff_answered_records_entry},
};

static const ev_emit contracts_approve_emits[] = {
    {.kind = STAFF_CONTRACTS_PLANNED_SET, .most = STAFF_SCHEDULE_ROWS_MAX / CONTRACTS_BATCH_ROWS,
     .entry = &staff_contracts_planned_set_entry},
    {.kind = STAFF_CONTRACTS_APPROVED, .most = 1, .entry = &staff_contracts_approved_entry},
    {.kind = STAFF_CONTRACTS_REJECTED, .most = 1, .entry = &staff_contracts_rejected_entry},
    {.kind = STAFF_ANSWERED_RECORDS, .most = 1, .entry = &staff_answered_records_entry},
};

static const ev_handler contracts_handlers[] = {
    {.kind = STAFF_CONTRACTS_PUT, .least = sizeof(staff_put_contract), .entry = &staff_contracts_put_entry,
     .handle = contracts_thunk_put, .emits = contracts_put_emits,
     .emit_count = sizeof contracts_put_emits / sizeof contracts_put_emits[0]},
    {.kind = STAFF_CONTRACTS_PUT_ROLE, .least = sizeof(staff_put_role), .entry = &staff_contracts_put_role_entry,
     .handle = contracts_thunk_put_role, .emits = contracts_put_role_emits,
     .emit_count = sizeof contracts_put_role_emits / sizeof contracts_put_role_emits[0]},
    {.kind = STAFF_CONTRACTS_APPROVE, .least = sizeof(staff_approve), .entry = &staff_contracts_approve_entry,
     .handle = contracts_thunk_approve, .emits = contracts_approve_emits,
     .emit_count = sizeof contracts_approve_emits / sizeof contracts_approve_emits[0]},
};

static const ev_fold contracts_book_folds[] = {
    {.kind = STAFF_CONTRACTS_CONTRACT_SET, .least = sizeof(staff_contract),
     .entry = &staff_contracts_contract_set_entry, .fold = contracts_book_thunk_contract_set},
    {.kind = STAFF_CONTRACTS_ROLE_SET, .least = sizeof(staff_role), .entry = &staff_contracts_role_set_entry,
     .fold = contracts_book_thunk_role_set},
    {.kind = STAFF_CONTRACTS_PLANNED_SET, .least = sizeof(staff_planned),
     .entry = &staff_contracts_planned_set_entry, .fold = contracts_book_thunk_planned_set},
    {.kind = STAFF_CONTRACTS_APPROVED, .least = sizeof(staff_approval), .entry = &staff_contracts_approved_entry,
     .fold = contracts_book_thunk_approved},
    {.kind = STAFF_CONTRACTS_REJECTED, .least = sizeof(staff_contract_refusal),
     .entry = &staff_contracts_rejected_entry, .fold = contracts_book_thunk_rejected},
};

static const ev_selector contracts_selectors[] = {
    {.name = "staff.contracts", .offset = offsetof(contracts_state, book), .bytes = sizeof(contracts_book),
     .folds = contracts_book_folds, .fold_count = sizeof contracts_book_folds / sizeof contracts_book_folds[0]},
};

static const ev_read contracts_reads[] = {
    {.selector = "staff.contracts", .bytes = sizeof(contracts_book)},
    {.selector = "staff.roster", .bytes = sizeof(shifts_roster)},
    {.selector = "venue.people", .bytes = sizeof(venue_people_people)},
};

const ev_module contracts_module = {
    .name = "staff.contracts",
    .handlers = contracts_handlers,
    .handler_count = sizeof contracts_handlers / sizeof contracts_handlers[0],
    .reads = contracts_reads,
    .read_count = sizeof contracts_reads / sizeof contracts_reads[0],
    .selectors = contracts_selectors,
    .selector_count = sizeof contracts_selectors / sizeof contracts_selectors[0],
    .state_bytes = sizeof(contracts_state),
};

const contracts_book *contracts_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(contracts_book));
}

const shifts_roster *contracts_read_roster(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(shifts_roster));
}

const venue_people_people *contracts_read_people(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(venue_people_people));
}

bool contracts_emit_contract_set(ev_out *out, const staff_contract *event) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_CONTRACT_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool contracts_emit_role_set(ev_out *out, const staff_role *event) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_ROLE_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool contracts_emit_approved(ev_out *out, const staff_approval *event) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_APPROVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool contracts_emit_rejected(ev_out *out, const staff_contract_refusal *event) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool contracts_emit_answered(ev_out *out, const staff_answered_records *event) {
    unsigned char *payload = ev_reserve(out, STAFF_ANSWERED_RECORDS, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *contracts_emit_planned(ev_out *out, const staff_planned *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_PLANNED_SET, STAFF_PLANNED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
