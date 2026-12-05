#include <stdint.h>
#include <string.h>

#include "lib/drv/secrets/src/secrets_internal.h"

static bool slot_sound(const secrets_slot *slot) {
    return slot->used == 1 && slot->name_len >= 1 && slot->name_len <= SECRETS_NAME_MAX && slot->host_len >= 1 &&
           slot->host_len <= CREDFILE_HOST_MAX && slot->value_len >= 1 && slot->value_len <= SECRETS_VALUE_MAX;
}

static bool slot_matches(const secrets_slot *slot, core_str_t name, core_str_t host) {
    core_str_t slot_name = {slot->name, slot->name_len};
    core_str_t slot_host = {slot->host, slot->host_len};
    return slot_sound(slot) && core_str_eq(slot_name, name) && secrets_same_host(host, slot_host);
}

static size_t find_slot(const secrets *store, core_str_t name, core_str_t host) {
    for (size_t position = 0; position < SECRETS_TAKEN; position++) {
        if (slot_matches(&store->slots[position], name, host)) {
            return position;
        }
    }
    return SECRETS_TAKEN;
}

static size_t free_slot(const secrets *store) {
    for (size_t position = 0; position < SECRETS_TAKEN; position++) {
        if (store->slots[position].used == 0) {
            return position;
        }
    }
    return SECRETS_TAKEN;
}

static bool printable(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < 0x21 || byte > 0x7E) {
            return false;
        }
    }
    return true;
}

static bool outside(const secrets *store, core_str_t view) {
    uintptr_t start = (uintptr_t)view.ptr;
    uintptr_t first = (uintptr_t)store;
    return start + view.len <= first || start >= first + sizeof *store;
}

static secrets_rc check_views(const secrets *store, core_str_t name, core_str_t host, core_str_t value) {
    if (!secrets_view_ok(name) || !secrets_view_ok(host) || !secrets_view_ok(value)) {
        return SECRETS_E_ARG;
    }
    if (name.len == 0 || host.len == 0 || value.len == 0) {
        return SECRETS_E_ARG;
    }
    if (!outside(store, name) || !outside(store, host) || !outside(store, value)) {
        return SECRETS_E_ARG;
    }
    return SECRETS_OK;
}

static secrets_rc check_take(const secrets *store, core_str_t name, core_str_t host, core_str_t value) {
    secrets_rc result = check_views(store, name, host, value);
    if (result != SECRETS_OK) {
        return result;
    }
    if (name.len > SECRETS_NAME_MAX || host.len > CREDFILE_HOST_MAX || value.len > SECRETS_VALUE_MAX) {
        return SECRETS_E_TOO_LONG;
    }
    return printable(host) ? SECRETS_OK : SECRETS_E_ARG;
}

static void fill_slot(secrets_slot *slot, core_str_t name, core_str_t host, core_str_t value) {
    secrets_wipe(slot, sizeof *slot);
    memcpy(slot->name, name.ptr, name.len);
    memcpy(slot->host, host.ptr, host.len);
    memcpy(slot->value, value.ptr, value.len);
    slot->name_len = (uint16_t)name.len;
    slot->host_len = (uint16_t)host.len;
    slot->value_len = (uint16_t)value.len;
    slot->used = 1;
}

secrets_rc secrets_take(secrets *store, core_str_t name, core_str_t host, core_str_t value) {
    secrets_rc result = store == NULL ? SECRETS_E_ARG : check_take(store, name, host, value);
    size_t position;
    if (result != SECRETS_OK) {
        return result;
    }
    position = find_slot(store, name, host);
    if (position == SECRETS_TAKEN) {
        position = free_slot(store);
    }
    if (position == SECRETS_TAKEN) {
        return SECRETS_E_FULL;
    }
    fill_slot(&store->slots[position], name, host, value);
    return SECRETS_OK;
}

core_str_t secrets_taken(const secrets *store, core_str_t name, core_str_t host) {
    size_t position;
    if (store == NULL || !secrets_view_ok(name) || !secrets_view_ok(host)) {
        return secrets_none();
    }
    position = find_slot(store, name, host);
    if (position == SECRETS_TAKEN) {
        return secrets_none();
    }
    return (core_str_t){store->slots[position].value, store->slots[position].value_len};
}

static bool held_for(const secrets *store, const secrets_slot *held, core_str_t host, core_str_t giver) {
    core_str_t from = {held->host, held->host_len};
    if (!slot_sound(held)) {
        return false;
    }
    if (secrets_same_host(host, from)) {
        return true;
    }
    return giver.len > 0 && secrets_same_host(giver, from) &&
           find_slot(store, (core_str_t){held->name, held->name_len}, host) == SECRETS_TAKEN;
}

core_str_t secrets_taken_at(const secrets *store, core_str_t host, uint32_t position) {
    uint32_t left = position;
    core_str_t giver = secrets_giver(store, host);
    for (size_t slot = 0; slot < SECRETS_TAKEN; slot++) {
        const secrets_slot *held = &store->slots[slot];
        if (!held_for(store, held, host, giver)) {
            continue;
        }
        if (left == 0) {
            return (core_str_t){held->value, held->value_len};
        }
        left--;
    }
    return secrets_none();
}
