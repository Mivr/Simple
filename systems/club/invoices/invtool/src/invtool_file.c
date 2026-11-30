#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

enum { MIME_TYPE_MAX = 255, HEX_PER_BYTE = 2, NIBBLE_BITS = 4, LETTER_VALUE = 10 };

static const uint64_t size_max = 4294967295u;
static const uint64_t modified_max = 4102444799u;

typedef struct {
    core_str_t drive_id;
    core_str_t path;
    core_str_t mime_type;
    uint8_t checksum[INVOICES_CHECKSUM_BYTES];
    uint64_t size;
    uint64_t modified;
} file_query_t;

static const char *const file_names[] = {"drive_file_id", "path", "md5", "size_bytes", "mime_type", "modified_utc_s"};

static bool hex_value(char digit, uint8_t *value) {
    if (digit >= '0' && digit <= '9') *value = (uint8_t)(digit - '0');
    else if (digit >= 'a' && digit <= 'f') *value = (uint8_t)(digit - 'a' + LETTER_VALUE);
    else if (digit >= 'A' && digit <= 'F') *value = (uint8_t)(digit - 'A' + LETTER_VALUE);
    else return false;
    return true;
}

bool invtool_md5_of(const json_value_t *value, uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    core_str_t digits;
    size_t position;
    if (!json_get_str(value, &digits) || digits.len != INVOICES_CHECKSUM_BYTES * HEX_PER_BYTE) return false;
    for (position = 0; position < INVOICES_CHECKSUM_BYTES; position++) {
        uint8_t high = 0, low = 0;
        const char *pair = digits.ptr + position * HEX_PER_BYTE;
        if (!hex_value(pair[0], &high) || !hex_value(pair[1], &low)) return false;
        checksum[position] = (uint8_t)(high << NIBBLE_BITS | low);
    }
    return true;
}

static bool drive_byte(char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') ||
           byte == '-' || byte == '_';
}

static bool drive_id_ok(core_str_t drive_id) {
    size_t position;
    if (drive_id.len == 0 || drive_id.len > INVOICES_DRIVE_ID_MAX) return false;
    for (position = 0; position < drive_id.len; position++) {
        if (!drive_byte(drive_id.ptr[position])) return false;
    }
    return true;
}

static bool first_args(const json_value_t *args, file_query_t *query, core_buf_t *text) {
    if (!invtool_required(args, "drive_file_id", text)) return false;
    if (!json_get_str(invtool_arg(args, "drive_file_id"), &query->drive_id) || !drive_id_ok(query->drive_id)) {
        return invtool_fail(text, "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.");
    }
    if (!invtool_required(args, "path", text)) return false;
    if (invtool_arg_text(args, "path", INVOICES_PATH_MAX, &query->path, text) != INVTOOL_ARG_GIVEN) return false;
    if (!invtool_required(args, "md5", text)) return false;
    if (invtool_md5_of(invtool_arg(args, "md5"), query->checksum)) return true;
    return invtool_fail(text, "md5: give the file's MD5 checksum as 32 hexadecimal digits.");
}

static bool last_args(const json_value_t *args, file_query_t *query, core_buf_t *text) {
    const json_value_t *modified = invtool_arg(args, "modified_utc_s");
    if (!invtool_required(args, "size_bytes", text)) return false;
    if (!invtool_whole(invtool_arg(args, "size_bytes"), size_max, &query->size) || query->size == 0) {
        return invtool_fail(text, "size_bytes: give a whole number from 1 to 4294967295.");
    }
    if (!invtool_required(args, "mime_type", text)) return false;
    if (!json_get_str(invtool_arg(args, "mime_type"), &query->mime_type) || query->mime_type.len > MIME_TYPE_MAX) {
        return invtool_fail(text, "mime_type: give the MIME type as text, at most 255 bytes.");
    }
    query->modified = 0;
    if (modified == NULL || invtool_whole(modified, modified_max, &query->modified)) return true;
    return invtool_fail(text, "modified_utc_s: give Unix seconds from 0 to 4102444799.");
}

static bool file_args(const json_value_t *args, file_query_t *query, core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, file_names, sizeof file_names / sizeof file_names[0], text)) return false;
    return first_args(args, query, text) && last_args(args, query, text);
}

static bool send_if_waiting(invtool_ctx_t *ctx, uint32_t invoice, uint8_t field, core_str_t value, bool *sent) {
    if (!invoices_text_waiting(ctx->texts, invoice, field)) return true;
    *sent = true;
    return invtool_send_text(ctx, invoice, field, value, true) == INVTOOL_SENT;
}

static void put_incomplete(core_buf_t *text, bool complete) {
    if (complete) return;
    invtool_put_line(text, "Warning: the path or Drive file id was not recorded completely; submit the file again to "
                           "complete it.");
}

static void answer_known(core_buf_t *text, invtool_ctx_t *ctx, const file_query_t *query, uint32_t invoice) {
    bool sent = false, complete = send_if_waiting(ctx, invoice, INVOICES_FIELD_PATH, query->path, &sent);
    core_str_t stored;
    complete = send_if_waiting(ctx, invoice, INVOICES_FIELD_DRIVE_ID, query->drive_id, &sent) && complete;
    invtool_put(text, "Already known: invoice ");
    invtool_put_u64(text, invoice);
    invtool_put_line(text, " has the same content; nothing added.");
    invtool_put_file_line(text, ctx, invoice);
    stored = invoices_text(ctx->texts, invoice, INVOICES_FIELD_DRIVE_ID);
    if (!core_str_eq(stored, query->drive_id)) {
        invtool_put(text, "This copy (Drive file ");
        invtool_put_str(text, query->drive_id);
        invtool_put(text, ", ");
        invtool_put_str(text, query->path);
        invtool_put_line(text, ") is not recorded.");
    }
    put_incomplete(text, complete);
    if (sent) invtool_put_warning(text, ctx);
}

static invoices_file_t file_command(const invtool_ctx_t *ctx, const file_query_t *query) {
    invoices_file_t file;
    memset(&file, 0, sizeof file);
    file.size = (uint32_t)query->size;
    file.seen_utc = ctx->env.call->now_utc;
    file.modified_utc = (int64_t)query->modified;
    memcpy(file.checksum, query->checksum, sizeof file.checksum);
    file.mime = invoices_mime_from_type(query->mime_type);
    file.path_len = (uint8_t)query->path.len;
    file.drive_id_len = (uint8_t)query->drive_id.len;
    return file;
}

static void answer_added(core_buf_t *text, invtool_ctx_t *ctx, const file_query_t *query, const ev_t *fact) {
    invoices_file_t added;
    bool complete;
    memset(&added, 0, sizeof added);
    if (!ev_get(fact, invtool_row(INVOICES_FILE_ADDED), &added, sizeof added)) added.invoice = 0;
    complete = invtool_send_text(ctx, added.invoice, INVOICES_FIELD_PATH, query->path, false) == INVTOOL_SENT &&
               invtool_send_text(ctx, added.invoice, INVOICES_FIELD_DRIVE_ID, query->drive_id, false) == INVTOOL_SENT;
    invtool_put(text, "Added invoice ");
    invtool_put_u64(text, added.invoice);
    invtool_put_line(text, ": waiting to be read.");
    invtool_put_file_line(text, ctx, added.invoice);
    put_incomplete(text, complete);
    invtool_put_warning(text, ctx);
}

static bool put_file_refusal(core_buf_t *text, invtool_result_t result) {
    if (result.outcome == INVTOOL_REFUSED && result.reason == INVOICES_REJECT_FULL) {
        invtool_put(text, "Refused: the invoice list is full (");
        invtool_put_u64(text, INVOICES_CAP);
        return invtool_fail(text, " files); nothing changed.");
    }
    return invtool_put_refusal(text, result, "the file");
}

static bool add_file(core_buf_t *text, invtool_ctx_t *ctx, const file_query_t *query) {
    invoices_file_t file = file_command(ctx, query);
    invtool_result_t result;
    uint32_t known = invoices_by_checksum(ctx->invoices, query->checksum);
    if (known == 0) {
        result = invtool_submit(ctx, INVOICES_ADD_FILE, &file, sizeof file, INVOICES_FILE_ADDED);
        if (result.outcome == INVTOOL_ANSWERED) {
            answer_added(text, ctx, query, result.fact);
            return true;
        }
        known = result.outcome == INVTOOL_NO_FACT ? invoices_by_checksum(ctx->invoices, query->checksum) : 0;
        if (known == 0) return put_file_refusal(text, result);
    }
    answer_known(text, ctx, query, known);
    return true;
}

bool invtool_submit_invoice_file(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    file_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!file_args(args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    return invtool_finish(text, is_error, add_file(text, bound, &query));
}
