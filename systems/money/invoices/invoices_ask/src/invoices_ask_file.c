#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { INVOICES_ASK_MIME_TYPE_MAX = 255, INVOICES_ASK_FILE_KEYS = 6, INVOICES_ASK_WAITING_KEYS = 2 };

typedef struct invoices_ask_file_query {
    core_str_t drive_id;
    core_str_t path;
    core_str_t digits;
    core_str_t mime_type;
    uint64_t size;
    uint64_t modified;
} invoices_ask_file_query;

static const char *const invoices_ask_file_names[INVOICES_ASK_FILE_KEYS] = {
    "drive_file_id", "path", "md5", "size_bytes", "mime_type", "modified_utc_s"};
static const char *const invoices_ask_waiting_names[INVOICES_ASK_WAITING_KEYS] = {"include_unreadable", "offset"};

static const args_field invoices_ask_drive_field = {
    .name = "drive_file_id", .missing = "drive_file_id: required.",
    .wrong = "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.", .low = 1,
    .high = INVOICES_DRIVE_ID_MAX};
static const args_field invoices_ask_path_field = {.name = "path", .missing = "path: required.",
                                                   .wrong = "path: give 1 to 255 bytes of text without line breaks.",
                                                   .low = 1, .high = INVOICES_PATH_MAX};
static const args_field invoices_ask_md5_field = {
    .name = "md5", .missing = "md5: required.", .wrong = "md5: give the file's MD5 checksum as 32 hexadecimal digits."};
static const args_field invoices_ask_size_field = {.name = "size_bytes", .missing = "size_bytes: required.",
                                                   .wrong = "size_bytes: give a whole number from 1 to 4294967295.",
                                                   .low = 1, .high = (int64_t)4294967295u};
static const args_field invoices_ask_mime_field = {.name = "mime_type", .missing = "mime_type: required.",
                                                   .wrong = "mime_type: give the MIME type as text, at most 255 bytes."};
static const args_field invoices_ask_modified_field = {
    .name = "modified_utc_s", .wrong = "modified_utc_s: give Unix seconds from 0 to 4102444799.", .low = 0,
    .high = 4102444799};
static const args_field invoices_ask_include_field = {.name = "include_unreadable",
                                                      .wrong = "include_unreadable: give true or false."};

static void invoices_ask_file_first(const invoices_ask_run *run, invoices_ask_file_query *query) {
    (void)argtext_drive_id(run->reader, &invoices_ask_drive_field, &query->drive_id);
    (void)argtext_printable(run->reader, &invoices_ask_path_field, &query->path);
    (void)argcode_md5(run->reader, &invoices_ask_md5_field, &query->digits);
}

static void invoices_ask_file_last(const invoices_ask_run *run, invoices_ask_file_query *query) {
    (void)args_u64(run->reader, &invoices_ask_size_field, &query->size);
    if (args_string(run->reader, &invoices_ask_mime_field, &query->mime_type) == ARGS_GIVEN &&
        query->mime_type.len > INVOICES_ASK_MIME_TYPE_MAX) {
        args_fail(run->reader, invoices_ask_mime_field.wrong);
    }
    (void)args_u64(run->reader, &invoices_ask_modified_field, &query->modified);
}

static void invoices_ask_send_file(const invoices_ask_run *run, const invoices_ask_file_query *query) {
    invoices_submit_file request = {.call = *run->call, .modified_utc = (int64_t)query->modified,
                                    .size = (uint32_t)query->size, .path_len = (uint16_t)query->path.len,
                                    .drive_id_len = (uint16_t)query->drive_id.len,
                                    .mime = invoices_ask_mime(query->mime_type)};
    core_str_t parts[2] = {query->path, query->drive_id};
    uint32_t tail_bytes = (uint32_t)(query->path.len + query->drive_id.len);
    (void)invoices_ask_checksum(query->digits, request.checksum);
    invoices_ask_commit(run->out, invoices_ask_emit_invoices_submit_file(run->out, &request, tail_bytes), parts, 2);
}

void invoices_ask_submit_file(const invoices_ask_run *run) {
    invoices_ask_file_query query;
    memset(&query, 0, sizeof query);
    if (invoices_ask_keys(run, invoices_ask_file_names, INVOICES_ASK_FILE_KEYS)) {
        invoices_ask_file_first(run, &query);
        invoices_ask_file_last(run, &query);
    }
    if (invoices_ask_settled(run)) return;
    invoices_ask_send_file(run, &query);
}

void invoices_ask_list_files(const invoices_ask_run *run) {
    invoices_answered_files answered;
    bool include = false;
    memset(&answered, 0, sizeof answered);
    if (invoices_ask_keys(run, invoices_ask_waiting_names, INVOICES_ASK_WAITING_KEYS)) {
        (void)args_bool(run->reader, &invoices_ask_include_field, &include);
        invoices_ask_offset(run, &answered.offset);
    }
    if (invoices_ask_settled(run)) return;
    answered.include_unreadable = include ? 1u : 0u;
    invoices_ask_answer_files(run, &answered);
}
