#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "lib/rt/dlog/dlog.h"
#include "systems/club/reservations/resv/resv.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, DIRECTORY_MODE = 0700, FILE_MODE = 0600, LOG_BYTES = 1048576 };

static const uint32_t top_change = 4294967295u;

static posix_fs_t directory;
static dlog_t log_file;
static unsigned char bytes[LOG_BYTES];
static _Alignas(8) unsigned char buffer[DLOG_REC_BYTES * 8];

static int fail(const char *what, int code) {
    fputs(what, stderr);
    fputc('\n', stderr);
    return code;
}

static bool read_input(const char *path, size_t *length) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    *length = fread(bytes, 1, sizeof bytes, stream);
    return fclose(stream) == 0 && *length > DLOG_HDR_BYTES && *length < sizeof bytes;
}

static bool keep_all(void *context, const ev_t *event) {
    (void)context;
    (void)event;
    return true;
}

static const ev_type_t *requested_row(void) {
    for (size_t index = 0; index < resv_n_types; index++) {
        if (resv_types[index].id == RESV_REQUESTED) {
            return &resv_types[index];
        }
    }
    return NULL;
}

static bool top_request(ev_t *event) {
    resv_request_t request;
    const uint8_t reservation[16] = {0x08, 0x00, 0x02};
    const uint8_t night[16] = {0x00, 0x00, 0x01};
    memset(&request, 0, sizeof request);
    memcpy(request.resv, reservation, sizeof request.resv);
    memcpy(request.event, night, sizeof request.event);
    memcpy(request.table, "T008", 4);
    request.at_utc = 1750000000;
    request.person = 1;
    request.change = top_change;
    request.kind = RESV_UPDATE;
    request.fields = RESV_F_PARTY;
    request.party = 3;
    memcpy(request.lang, "en", 2);
    return requested_row() != NULL && ev_put(event, requested_row(), &request, sizeof request);
}

static int append_top(const char *name) {
    ev_t event;
    uint64_t events = 0;
    uint64_t torn = 0;
    ports_kfs_t files = posix_fs_port(&directory);
    core_str_t key = core_str_from_cstr(name);
    if (dlog_open(&log_file, files, key, 1, buffer, sizeof buffer, keep_all, NULL, &events, &torn) != DLOG_OK || torn != 0) {
        return fail("the log could not be opened", EXIT_FAILED);
    }
    if (!top_request(&event)) {
        return fail("the fact could not be built", EXIT_FAILED);
    }
    event.h.seq = dlog_next_seq(&log_file);
    return dlog_append(&log_file, &event) == DLOG_OK ? 0 : fail("the fact could not be appended", EXIT_FAILED);
}

static int copy_and_append(const char *input) {
    size_t length = 0;
    ports_kfs_t files = posix_fs_port(&directory);
    const char *name = "club.dlog";
    if (!read_input(input, &length)) {
        return fail("cannot read the input log", EXIT_USAGE);
    }
    if (files.ops->replace(files.ctx, core_str_from_cstr(name), bytes, length, FILE_MODE) != PORTS_KFS_OK) {
        return fail("cannot write the output log", EXIT_FAILED);
    }
    return append_top(name);
}

int main(int count, char **arguments) {
    int code;
    if (count != 3) {
        return fail("usage: cases_seed_top <input log> <output directory>", EXIT_USAGE);
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[2], DIRECTORY_MODE) != PORTS_KFS_OK) {
        return fail("cannot open the output directory", EXIT_USAGE);
    }
    code = copy_and_append(arguments[1]);
    posix_fs_close(&directory);
    return code;
}
