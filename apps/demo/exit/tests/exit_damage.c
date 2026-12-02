#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_damage.h"

enum { DAMAGE_FILE_BYTES = 256 * 1024, HEADER_CRC_AT = 60 };

exit_base exit_damage_base;
exit_record exit_base_records[EXIT_RECORDS];

static unsigned char base_bytes[DAMAGE_FILE_BYTES];
static unsigned char damaged[DAMAGE_FILE_BYTES];
static unsigned char current[DAMAGE_FILE_BYTES];
static exit_states hosted;
static exit_states folded;

static void add_record(uint32_t index) {
    const exit_record *record = &exit_base_records[index];
    exit_group *group = &exit_damage_base.groups[exit_damage_base.group_count - 1u];
    bool fresh = exit_damage_base.group_count == 0 || group->start != record->group;
    if (fresh) {
        group = &exit_damage_base.groups[exit_damage_base.group_count++];
        memset(group, 0, sizeof *group);
        group->start = record->group;
        group->first = index;
    }
    group->records++;
    group->commit = record->offset + record->size;
    if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) group->stepped = true;
}

bool exit_damage_prepare(void) {
    uint32_t count;
    memset(&exit_damage_base, 0, sizeof exit_damage_base);
    if (exit_clean_run() != EVHOST_IDLE) return false;
    evhost_close(&exit_host);
    if (!exit_file_read(base_bytes, sizeof base_bytes, &exit_damage_base.size)) return false;
    count = exit_walk();
    if (count == EXIT_NOT_FOUND) return false;
    memcpy(exit_base_records, exit_records, sizeof exit_base_records);
    exit_damage_base.record_count = count;
    for (uint32_t index = 0; index < count; index++) add_record(index);
    return exit_damage_base.groups[exit_damage_base.group_count - 1u].commit + RAWFILE_COMMIT_BYTES ==
           exit_damage_base.size;
}

uint32_t exit_step_group(uint32_t which) {
    uint32_t stepped = 0;
    uint32_t wanted = which;
    for (uint32_t group = 0; group < exit_damage_base.group_count; group++) stepped += exit_damage_base.groups[group].stepped;
    if (which == UINT32_MAX) wanted = stepped - 1u;
    if (which == UINT32_MAX - 1u) wanted = stepped / 2u;
    for (uint32_t group = 0; group < exit_damage_base.group_count; group++) {
        if (!exit_damage_base.groups[group].stepped) continue;
        if (wanted == 0) return group;
        wanted--;
    }
    return EXIT_NOT_FOUND;
}

uint32_t exit_last_group(void) {
    return exit_damage_base.group_count - 1u;
}

uint32_t exit_record_of(uint32_t group, uint32_t which) {
    const exit_group *chosen = &exit_damage_base.groups[group];
    uint32_t position = which >= chosen->records ? chosen->records - 1u : which;
    return chosen->first + position;
}

uint64_t exit_head_at(const exit_record *record) {
    return record->type == RAWFILE_RECEIVED ? RAWFILE_RECEIVED_HEAD_AT : RAWFILE_EVENT_HEAD_AT;
}

uint8_t exit_byte_of_base(uint64_t offset) {
    return offset < exit_damage_base.size ? base_bytes[offset] : 0;
}

static void seal_header(void) {
    uint32_t crc = rawfile_crc32c(damaged, HEADER_CRC_AT);
    for (uint32_t index = 0; index < 4u; index++) damaged[HEADER_CRC_AT + index] = (uint8_t)(crc >> (8u * index));
}

static void write_damaged(const exit_damage *damage) {
    memcpy(damaged, base_bytes, exit_damage_base.size);
    damaged[damage->offset] = (uint8_t)(damaged[damage->offset] ^ damage->flip);
    if (damage->seal == EXIT_SEAL_RECORD) (void)rawfile_seal(damaged + damage->record_at, damage->record_bytes);
    if (damage->seal == EXIT_SEAL_HEADER) seal_header();
    exit_reset();
    (void)exit_file_write(damaged, exit_damage_base.size);
}

bool exit_file_equals_damaged(void) {
    uint64_t size = 0;
    if (!exit_file_read(current, sizeof current, &size)) return false;
    return size == exit_damage_base.size && memcmp(current, damaged, (size_t)size) == 0;
}

static bool poison_mark_present(void) {
    static const char mark[] = "events.poisoned";
    ports_kfs_t files = simfs_port(&exit_fs);
    size_t size = 0;
    core_str_t name = {.ptr = mark, .len = sizeof mark - 1u};
    return files.ops->read_all(files.ctx, name, NULL, 0, &size) != PORTS_KFS_E_NOT_FOUND;
}

static void judge_refusal(exit_damage_findings *found, uint64_t steps) {
    uint32_t size = 0;
    found->state_shown = evhost_is_open(&exit_host) || evhost_state(&exit_host, DEMO_KIOSK, 0, &size) != NULL;
    found->file_unchanged = exit_file_equals_damaged();
    found->steps_unchanged = simfs_steps(&exit_fs) == steps;
    found->poisoned = exit_guard.poisoned || poison_mark_present();
    found->delivered = exit_outlet.count;
    found->refusal_stable = exit_open_app(&demo_application, NULL) == found->host;
    evhost_close(&exit_host);
}

static void judge_opened(exit_damage_findings *found) {
    found->state_shown = true;
    found->poisoned = exit_guard.poisoned || poison_mark_present();
    (void)exit_host_states(&exit_host, &hosted);
    exit_fold(exit_walk(), &folded);
    found->states_differ = exit_states_differ(&hosted, &folded);
    evhost_close(&exit_host);
}

void exit_damage_run(const exit_damage *damage, exit_damage_findings *found) {
    static evreplay_report replayed;
    static evhost_report opened;
    uint64_t steps;
    memset(found, 0, sizeof *found);
    write_damaged(damage);
    steps = simfs_steps(&exit_fs);
    found->replay = exit_replay(&demo_application, false, &replayed);
    found->replay_offset = replayed.offset;
    found->replay_torn = replayed.torn_bytes;
    found->host = exit_open_app(&demo_application, &opened);
    found->host_torn = opened.torn_bytes;
    if (found->host == EVHOST_OK) judge_opened(found);
    else judge_refusal(found, steps);
}

static uint32_t judge_replay(const exit_damage_expect *expect, const exit_damage_findings *found) {
    uint32_t wrong = found->replay != expect->replay ? 1u : 0u;
    bool located = expect->replay != EVREPLAY_SAME && expect->replay != EVREPLAY_CORRUPT && expect->replay != EVREPLAY_ARG;
    if (located && found->replay_offset != expect->replay_offset) wrong |= 2u;
    if (expect->replay == EVREPLAY_SAME && found->replay_torn != expect->torn_bytes) wrong |= 4u;
    return wrong;
}

static uint32_t judge_opened_host(const exit_damage_expect *expect, const exit_damage_findings *found) {
    uint32_t wrong = found->states_differ != 0 ? 32u : 0u;
    if (found->host_torn != expect->torn_bytes) wrong |= 64u;
    return wrong;
}

static uint32_t judge_refused_host(const exit_damage_findings *found) {
    uint32_t wrong = !found->file_unchanged || !found->steps_unchanged ? 128u : 0u;
    if (found->state_shown || found->delivered != 0 || !found->refusal_stable) wrong |= 256u;
    return wrong;
}

static uint32_t judge_host(const exit_damage_expect *expect, const exit_damage_findings *found) {
    uint32_t wrong = found->host != expect->host ? 8u : 0u;
    if (found->poisoned) wrong |= 16u;
    if (expect->answer != EXIT_REFUSED) return wrong | judge_opened_host(expect, found);
    return wrong | judge_refused_host(found);
}

uint32_t exit_damage_judge(const exit_damage_expect *expect, const exit_damage_findings *found) {
    return judge_replay(expect, found) | judge_host(expect, found);
}
