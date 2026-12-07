#include <string.h>

#include "tools/dump/old/dump_old.h"
#include "tools/loggen/tests/loggenkit.h"
#include "tools/parity/old/parity_old.h"

enum {
    KIT_FILES = 8,
    KIT_DATA = 50331648,
    KIT_STORE = KIT_DATA + 65536,
    KIT_TRANSCRIPT = 8388608,
    KIT_WHY = 1024,
    KIT_COUNT_LINES = 64,
    KIT_LINE_BYTES = 640,
    KIT_FRAGMENT_BYTES = 96
};

static parity_old_runner runner;
static case_file parsed;
static simfs_t sim;
static _Alignas(16) unsigned char store[KIT_STORE];
static char transcript_room[KIT_TRANSCRIPT];
static char why_room[KIT_WHY];
static char file_room[LOGGEN_FILE_BYTES + 1];
static loggen_t generator;
static hub_t hub;
static _Alignas(64) unsigned char memory[DUMP_OLD_MEMORY_BYTES];
static dump_old_writer writer;
static char count_lines[KIT_COUNT_LINES][KIT_LINE_BYTES];
static uint32_t count_line_total;
static char fragments[LOGGENKIT_WATCHES][KIT_FRAGMENT_BYTES];
static uint32_t hits[LOGGENKIT_WATCHES];

static bool no_body(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    (void)into;
    return false;
}

static bool open_runner(bool seeded) {
    size_t need = simfs_storage_bytes(KIT_FILES, KIT_DATA);
    memset(hits, 0, sizeof hits);
    if (need == 0 || need > sizeof store || !simfs_init(&sim, store, need, KIT_FILES, KIT_DATA)) {
        return false;
    }
    parity_old_prepare(&runner, simfs_port(&sim), (parity_old_bodies){NULL, no_body});
    return !seeded || parity_old_seed(&runner) == PARITY_OLD_OK;
}

bool loggenkit_fresh(void) {
    return open_runner(true);
}

bool loggenkit_fresh_empty(void) {
    return open_runner(false);
}

const char *loggenkit_transcript(void) {
    return transcript_room;
}

void loggenkit_watch(const char *fragment, uint32_t slot) {
    if (slot < LOGGENKIT_WATCHES && strlen(fragment) < KIT_FRAGMENT_BYTES) {
        strcpy(fragments[slot], fragment);
    }
}

uint32_t loggenkit_hits(uint32_t slot) {
    return slot < LOGGENKIT_WATCHES ? hits[slot] : 0;
}

static void count_watched(const char *text) {
    for (uint32_t slot = 0; slot < LOGGENKIT_WATCHES; slot++) {
        const char *found = text;
        while (fragments[slot][0] != '\0' && (found = strstr(found, fragments[slot])) != NULL) {
            hits[slot]++;
            found += strlen(fragments[slot]);
        }
    }
}

static uint32_t count_refused(const char *text) {
    uint32_t refused = 0;
    const char *line = strchr(text, '\n');
    while (line != NULL && line[1] != '\0') {
        const char *flag = strchr(line + 1, ' ');
        if (flag != NULL && flag[1] == '1' && flag[2] == ' ') {
            refused++;
        }
        line = strchr(line + 1, '\n');
    }
    return refused;
}

bool loggenkit_run_text(const char *text, size_t length) {
    core_buf_t why;
    core_buf_t transcript;
    parity_old_prepare(&runner, simfs_port(&sim), (parity_old_bodies){NULL, no_body});
    if (!core_buf_init(&why, why_room, sizeof why_room) || !core_buf_init(&transcript, transcript_room, sizeof transcript_room)) {
        return false;
    }
    if (case_read(&parsed, (core_str_t){text, length}, &why) != CASE_OK) {
        return false;
    }
    return parity_old_run(&runner, &parsed, &transcript) == PARITY_OLD_OK;
}

static bool run_generated(core_buf_t *file, loggenkit_summary *summary) {
    bool fine = loggenkit_run_text(core_buf_cstr(file), core_buf_len(file));
    summary->steps += parsed.step_count;
    summary->refused += count_refused(transcript_room);
    count_watched(transcript_room);
    return fine;
}

bool loggenkit_run_chain(const loggen_config *config, loggenkit_summary *summary) {
    core_buf_t file;
    loggen_rc result = LOGGEN_OK;
    memset(summary, 0, sizeof *summary);
    if (!loggen_start(&generator, config)) {
        return false;
    }
    while (result == LOGGEN_OK) {
        core_buf_init(&file, file_room, sizeof file_room);
        result = loggen_next_file(&generator, &file);
        if (result != LOGGEN_OK) {
            break;
        }
        summary->files++;
        if (!run_generated(&file, summary)) {
            summary->failed_files++;
            return false;
        }
    }
    return result == LOGGEN_DONE;
}

static bool keep_line(void *context, core_str_t text) {
    (void)context;
    if (count_line_total < KIT_COUNT_LINES && text.len < KIT_LINE_BYTES && memchr(text.ptr, ' ', text.len) != NULL) {
        const char *space = memchr(text.ptr, ' ', text.len);
        size_t name_bytes = (size_t)(space - text.ptr);
        if (name_bytes >= 7u && memcmp(text.ptr + name_bytes - 6u, "counts", 6) == 0) {
            memcpy(count_lines[count_line_total], text.ptr, text.len);
            count_lines[count_line_total][text.len] = '\0';
            count_line_total++;
        }
    }
    return true;
}

static uint64_t event_total;

uint64_t loggenkit_events(void) {
    return event_total;
}

bool loggenkit_dump(void) {
    dump_old_config config = {&hub, memory, sizeof memory, simfs_port(&sim), {NULL, keep_line}, &writer};
    dump_old_report report;
    count_line_total = 0;
    dump_old_families(&writer, DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY);
    if (dump_old_run(&config, &report) != DUMP_OLD_OK) {
        return false;
    }
    event_total = report.events;
    return true;
}

static bool line_named(const char *line, const char *name) {
    size_t length = strlen(name);
    return strncmp(line, name, length) == 0 && line[length] == ' ';
}

static bool read_key(const char *line, const char *key, uint64_t *value) {
    char needle[KIT_FRAGMENT_BYTES];
    const char *found;
    size_t place = 0;
    if (strlen(key) + 3u > sizeof needle) {
        return false;
    }
    strcpy(needle, " ");
    strcat(needle, key);
    strcat(needle, "=");
    found = strstr(line, needle);
    if (found == NULL) {
        return false;
    }
    *value = 0;
    for (found += strlen(needle); found[place] >= '0' && found[place] <= '9'; place++) {
        *value = *value * 10u + (uint64_t)(found[place] - '0');
    }
    return place > 0;
}

static uint64_t value_of_one(const char *line_name, const char *key) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < count_line_total; index++) {
        if (line_named(count_lines[index], line_name) && read_key(count_lines[index], key, &value)) {
            return value;
        }
    }
    return UINT64_MAX;
}

uint64_t loggenkit_value(const char *line_name, const char *key) {
    char first[KIT_FRAGMENT_BYTES];
    const char *plus = strchr(key, '+');
    uint64_t head;
    uint64_t tail;
    if (plus == NULL || (size_t)(plus - key) >= sizeof first) {
        return value_of_one(line_name, key);
    }
    memcpy(first, key, (size_t)(plus - key));
    first[plus - key] = '\0';
    head = value_of_one(line_name, first);
    tail = value_of_one(line_name, plus + 1);
    return head == UINT64_MAX || tail == UINT64_MAX ? UINT64_MAX : head + tail;
}

size_t loggenkit_log_image(unsigned char *into, size_t capacity) {
    size_t size = 0;
    ports_kfs_t files = simfs_port(&sim);
    return files.ops->read_all(files.ctx, app_log_name(), into, capacity, &size) == PORTS_KFS_OK ? size : 0;
}

uint64_t loggenkit_stage_mask(const char *const *names, size_t count) {
    uint64_t mask = 0;
    for (size_t index = 0; index < count; index++) {
        for (uint32_t stage = 0; stage < loggen_stage_count(); stage++) {
            if (strcmp(names[index], loggen_stage_name(stage)) == 0) {
                mask |= (uint64_t)1u << stage;
            }
        }
    }
    return mask;
}
