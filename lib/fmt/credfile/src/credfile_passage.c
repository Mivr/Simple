#include <string.h>

#include "lib/fmt/credfile/src/credfile_internal.h"

static const char passage_suffix[] = "_TAKEN_HOSTS";

enum { PASSAGE_SUFFIX_BYTES = sizeof passage_suffix - 1 };

bool credfile_names_passage(core_str_t key) {
    core_str_t suffix = {passage_suffix, PASSAGE_SUFFIX_BYTES};
    return key.len > PASSAGE_SUFFIX_BYTES &&
           core_str_eq((core_str_t){key.ptr + key.len - PASSAGE_SUFFIX_BYTES, PASSAGE_SUFFIX_BYTES}, suffix);
}

static credfile_hosts passage_hosts(const credfile *file, size_t index) {
    credfile_hosts hosts;
    if (!credfile_split_hosts(credfile_entry_value(file, &file->entry[index]), &hosts)) {
        memset(&hosts, 0, sizeof hosts);
    }
    return hosts;
}

static bool shares_destination(const credfile_hosts *mine, const credfile_hosts *theirs) {
    for (uint32_t own = 1; own < mine->count && own < CREDFILE_HOSTS; own++) {
        for (uint32_t other = 1; other < theirs->count && other < CREDFILE_HOSTS; other++) {
            if (core_str_eq(mine->host[own], theirs->host[other])) {
                return true;
            }
        }
    }
    return false;
}

bool credfile_passage_fits(const credfile *file, size_t index, credfile_why *reason) {
    credfile_hosts mine = passage_hosts(file, index);
    for (size_t before = 0; before < index; before++) {
        credfile_hosts theirs;
        if (file->entry[before].kind != CREDFILE_PASSAGE) {
            continue;
        }
        theirs = passage_hosts(file, before);
        if (core_str_eq(mine.host[0], theirs.host[0])) {
            *reason = CREDFILE_WHY_TAKES_TWICE;
            return false;
        }
        if (shares_destination(&mine, &theirs)) {
            *reason = CREDFILE_WHY_PASSES_TWICE;
            return false;
        }
    }
    return true;
}

credfile_hosts credfile_passage_at(const credfile *file, uint32_t position) {
    credfile_hosts none;
    uint32_t left = position;
    memset(&none, 0, sizeof none);
    if (file == NULL || file->count > CREDFILE_KEYS) {
        return none;
    }
    for (size_t index = 0; index < file->count; index++) {
        if (file->entry[index].kind != CREDFILE_PASSAGE) {
            continue;
        }
        if (left == 0) {
            return passage_hosts(file, index);
        }
        left--;
    }
    return none;
}
