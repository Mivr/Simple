#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evhost/src/evhost_internal.h"

static const evhost_rc INBOX_RESULTS[] = {
    [EVINBOX_OK] = EVHOST_OK,          [EVINBOX_ARG] = EVHOST_ARG,     [EVINBOX_NOT_INPUT] = EVHOST_NOT_INPUT,
    [EVINBOX_INVALID] = EVHOST_INVALID, [EVINBOX_FULL] = EVHOST_FULL,
};

static evhost_rc input_check(const evhost *host, const evhost_input *input) {
    const evplan_kind *kind = evplan_kind_of(&host->plan, input->system, input->kind);
    const unsigned char *payload = input->payload;
    if (kind == NULL || kind->entry == NULL || (kind->flags & EVPLAN_INPUT) == 0) return EVHOST_NOT_INPUT;
    if (input->kind == EV_KIND_STARTED) return EVHOST_NOT_INPUT;
    if (input->len > EV_MAX_PAYLOAD_BYTES) return EVHOST_INVALID;
    if (evcat_layout(kind->entry, payload, input->len) != EVCAT_VALID) return EVHOST_INVALID;
    if (evcat_values(kind->entry, payload, input->len) != EVCAT_VALID) return EVHOST_INVALID;
    return EVHOST_FULL;
}

static evhost_rc damaged_inbox(evhost *host) {
    return host->delivering ? EVHOST_DAMAGED : evhost_fail(host, EVHOST_DAMAGED);
}

static evhost_rc hold_entry(evhost *host, const evhost_input *input) {
    evhost_rc checked = input_check(host, input);
    if (checked != EVHOST_FULL) return checked;
    evhost_wait_hold(host, input);
    return EVHOST_OK;
}

static evhost_rc push_entry(evhost *host, const evhost_input *input) {
    evinbox_entry entry = {.kind = input->kind, .len = input->len, .payload = input->payload};
    evinbox_rc result;
    if (evhost_wait_holds(host, input)) return hold_entry(host, input);
    result = evinbox_push(&host->inboxes[input->system], &entry);
    if ((uint32_t)result >= sizeof INBOX_RESULTS / sizeof INBOX_RESULTS[0]) return EVHOST_ARG;
    return INBOX_RESULTS[result];
}

evhost_rc evhost_push(evhost *host, const evhost_input *input) {
    if (host == NULL || input == NULL) return EVHOST_ARG;
    if (!host->open) return EVHOST_NOT_OPEN;
    if (input->system >= evplan_system_count(&host->plan) || (input->payload == NULL && input->len > 0)) return EVHOST_ARG;
    if (!evinbox_sound(&host->inboxes[input->system])) return damaged_inbox(host);
    if (host->free_bytes < host->push_mark) return input_check(host, input);
    return push_entry(host, input);
}
