#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

static const char CALL_SUFFIX[] = ".imported_call";

uint64_t convert_load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = count; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

void convert_store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

size_t convert_round8(size_t bytes) {
    return (bytes + CONVERT_ALIGN - 1u) / CONVERT_ALIGN * CONVERT_ALIGN;
}

convert_rc convert_fail(convert *frame, convert_rc result) {
    if (frame->failure == CONVERT_OK) frame->failure = result;
    return frame->failure;
}

static evreplay_config replay_config_of(const convert_config *config) {
    evreplay_config replay;
    memset(&replay, 0, sizeof replay);
    replay.application = config->application;
    replay.files = config->files;
    replay.tables = config->tables;
    replay.scratch = config->scratch;
    replay.scratch_bytes = config->scratch_bytes;
    replay.group_bytes = config->group_bytes;
    replay.window_bytes = config->window_bytes;
    return replay;
}

static size_t area_bytes(uint32_t group_bytes) {
    return convert_round8((size_t)group_bytes + RAWFILE_COMMIT_BYTES);
}

size_t convert_memory_bytes(const convert_config *config) {
    evreplay_config replay;
    size_t replay_bytes;
    if (config == NULL || config->application == NULL) return 0;
    replay = replay_config_of(config);
    replay_bytes = evreplay_memory_bytes(&replay);
    if (replay_bytes == 0) return 0;
    return 2u * area_bytes(config->group_bytes) + CONVERT_OLD_WINDOW_RECORDS * CONVERT_OLD_RECORD_BYTES + replay_bytes;
}

static bool names_fit(const convert_config *config) {
    if (config->name.ptr == NULL || config->name.len == 0 || config->name.len > CONVERT_NAME_MAX_BYTES) return false;
    return config->old_name.ptr != NULL && config->old_name.len > 0 && config->old_name.len <= PORTS_KFS_NAME_MAX;
}

static bool ports_present(const convert_config *config) {
    if (config->old_files.ops == NULL || config->files.ops == NULL || config->random.ops == NULL) return false;
    return config->mover.move != NULL;
}

static bool config_holds(const convert_config *config) {
    size_t need = convert_memory_bytes(config);
    if (need == 0 || config->memory == NULL || config->memory_bytes < need) return false;
    if ((uintptr_t)config->memory % CONVERT_ALIGN != 0) return false;
    if (config->mappings == NULL && config->mapping_count > 0) return false;
    if (config->mapping_count > CONVERT_MAX_MAPPINGS) return false;
    return names_fit(config) && ports_present(config);
}

static void carve(convert *frame) {
    size_t area = area_bytes(frame->config.group_bytes);
    frame->area_bytes = (uint32_t)area;
    frame->group = frame->config.memory;
    frame->staged = frame->group + area;
    frame->window = frame->staged + area;
    frame->replay_memory = frame->window + CONVERT_OLD_WINDOW_RECORDS * CONVERT_OLD_RECORD_BYTES;
    frame->replay_bytes = frame->config.memory_bytes - (size_t)(frame->replay_memory - frame->config.memory);
    memset(frame->group, 0, 2u * area);
}

static bool field_is(const ev_field *field, const char *name, ev_scalar scalar, uint32_t offset) {
    if (field->name == NULL || strcmp(field->name, name) != 0) return false;
    if (field->scalar != scalar || field->offset != offset || field->count != 1) return false;
    return field->role == EV_PLAIN;
}

static bool call_layout(const ev_entry *entry) {
    if (entry->fixed_bytes != CONVERT_CALL_BYTES || entry->tail != EV_TAIL_NONE) return false;
    if (entry->field_count != 3 || entry->fields == NULL) return false;
    if (!field_is(&entry->fields[0], "person", EV_U32, offsetof(convert_call, person))) return false;
    if (!field_is(&entry->fields[1], "toolset", EV_U16, offsetof(convert_call, toolset))) return false;
    return field_is(&entry->fields[2], "tool", EV_U16, offsetof(convert_call, tool));
}

static bool call_named(const ev_entry *entry, const char *subsystem) {
    size_t length = strlen(subsystem);
    if (entry == NULL || entry->name == NULL || strncmp(entry->name, subsystem, length) != 0) return false;
    return strcmp(entry->name + length, CALL_SUFFIX) == 0;
}

static convert_rc subsystem_call(convert *frame, uint16_t system, uint16_t index) {
    const ev_subsystem *subsystem = &frame->config.application->systems[system]->subsystems[index];
    const ev_catalog *catalog = subsystem->catalog;
    for (uint16_t entry = 0; catalog != NULL && entry < catalog->entry_count; entry++) {
        if (!call_named(catalog->entries[entry], subsystem->name)) continue;
        if (frame->call_kind[system] != EV_NO_KIND || !call_layout(catalog->entries[entry])) {
            frame->report.system = system;
            return CONVERT_CALL_ENTRY;
        }
        frame->call_kind[system] = (uint16_t)((index + EV_SCOPE_FIRST_SUBSYSTEM) * EV_SCOPE_KINDS + entry);
    }
    return CONVERT_OK;
}

static convert_rc find_call_kinds(convert *frame) {
    const ev_application *application = frame->config.application;
    convert_rc result = CONVERT_OK;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) frame->call_kind[system] = EV_NO_KIND;
    for (uint16_t system = 0; system < application->system_count && result == CONVERT_OK; system++) {
        const ev_system *declared = application->systems[system];
        for (uint16_t index = 0; index < declared->subsystem_count && result == CONVERT_OK; index++) {
            result = subsystem_call(frame, system, index);
        }
    }
    return result;
}

static uint16_t claimers(const convert_config *config, uint16_t type) {
    uint16_t count = type == CONVERT_OLD_CALLED ? 1u : 0u;
    for (uint16_t index = 0; index < config->mapping_count; index++) {
        if (config->mappings[index].claims(type)) count++;
    }
    return count;
}

static convert_rc check_mappings(convert *frame) {
    const convert_config *config = &frame->config;
    for (uint16_t index = 0; index < config->mapping_count; index++) {
        if (config->mappings[index].claims == NULL || config->mappings[index].record == NULL) return CONVERT_ARG;
    }
    for (uint32_t type = 0; type <= UINT16_MAX; type++) {
        if (claimers(config, (uint16_t)type) <= 1u) continue;
        frame->report.old_type = (uint16_t)type;
        return CONVERT_CLAIMS;
    }
    return CONVERT_OK;
}

static convert_rc check_wiring(convert *frame) {
    evwire_args args = {frame->config.application, EVWIRE_STRICT};
    return evwire_check(&args, &frame->report.wiring) == EVWIRE_OK ? CONVERT_OK : CONVERT_WIRING;
}

convert_rc convert_setup(convert *frame, const convert_config *config) {
    convert_rc result;
    if (!config_holds(config)) return CONVERT_ARG;
    frame->config = *config;
    carve(frame);
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        frame->next_seq[system] = 1;
        frame->last_time[system] = INT64_MIN;
    }
    result = check_wiring(frame);
    if (result == CONVERT_OK) result = find_call_kinds(frame);
    if (result == CONVERT_OK) result = check_mappings(frame);
    return result;
}
