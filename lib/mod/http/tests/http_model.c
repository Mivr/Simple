#include "lib/mod/http/tests/http_model.h"

#include <string.h>

typedef struct model_phrase {
    uint16_t status;
    const char *phrase;
} model_phrase;

static const model_phrase model_phrases[] = {
    {200, "OK"}, {201, "Created"}, {202, "Accepted"}, {203, "Non-Authoritative Information"},
    {205, "Reset Content"}, {206, "Partial Content"}, {300, "Multiple Choices"}, {301, "Moved Permanently"},
    {302, "Found"}, {303, "See Other"}, {307, "Temporary Redirect"}, {308, "Permanent Redirect"},
    {400, "Bad Request"}, {401, "Unauthorized"}, {403, "Forbidden"}, {404, "Not Found"},
    {405, "Method Not Allowed"}, {406, "Not Acceptable"}, {408, "Request Timeout"}, {409, "Conflict"},
    {410, "Gone"}, {411, "Length Required"}, {412, "Precondition Failed"}, {413, "Content Too Large"},
    {414, "URI Too Long"}, {415, "Unsupported Media Type"}, {416, "Range Not Satisfiable"},
    {417, "Expectation Failed"}, {421, "Misdirected Request"}, {422, "Unprocessable Content"},
    {426, "Upgrade Required"}, {428, "Precondition Required"}, {429, "Too Many Requests"},
    {431, "Request Header Fields Too Large"}, {500, "Internal Server Error"}, {501, "Not Implemented"},
    {502, "Bad Gateway"}, {503, "Service Unavailable"}, {504, "Gateway Timeout"},
    {505, "HTTP Version Not Supported"},
};

static const char *const model_methods[] = {"POST", "GET", "HEAD", "PUT", "DELETE", "OPTIONS", "PATCH"};

static http_model_answer model_status(uint16_t status) {
    http_model_answer answer = {.answers = true, .retry = false, .status = status, .allow = 0, .serve = 0};
    return answer;
}

static http_model_answer model_declaring(void) {
    http_model_answer answer = model_status(503);
    answer.retry = true;
    return answer;
}

static bool model_rows_readable(const endpoints_rows *rows) {
    if (rows == NULL || rows->endpoint_count > 8) return false;
    for (uint32_t index = 0; index < rows->endpoint_count; index++) {
        if (rows->endpoints[index].path_bytes > 64) return false;
    }
    return true;
}

static bool model_row_holds(const endpoints_endpoint *row, const unsigned char *path, uint32_t path_bytes) {
    if (row->accepted == 0 || row->path_bytes == 0 || row->path_bytes != path_bytes) return false;
    return memcmp(row->path, path, path_bytes) == 0;
}

static http_model_answer model_rows(const http_model_scene *scene, uint32_t path_bytes, uint8_t verb) {
    const endpoints_rows *rows = scene->rows;
    http_model_answer answer = model_status(404);
    if (!model_rows_readable(rows) || path_bytes > scene->tail_bytes || scene->tail == NULL) return answer;
    for (uint32_t index = 0; index < rows->endpoint_count; index++) {
        const endpoints_endpoint *row = &rows->endpoints[index];
        if (!model_row_holds(row, scene->tail, path_bytes)) continue;
        if (verb >= 1 && verb <= 7 && ((row->verbs >> (verb - 1)) & 1) != 0) answer.answers = false;
        answer.serve = row->serve;
        answer.status = 405;
        answer.allow = row->verbs;
        return answer;
    }
    return answer;
}

http_model_answer http_model_refused(const http_model_scene *scene, const http_refused *event) {
    http_model_answer answer;
    if (event->reason == 1) return model_status(event->status);
    if (scene->time_us == INT64_MIN || event->reason == 2) return model_status(503);
    if (!scene->complete) return model_declaring();
    if (event->reason == 3 || event->reason == 4) return model_status(403);
    if (event->reason != 5) return model_status(500);
    answer = model_rows(scene, event->path_bytes, event->verb);
    return answer.answers ? answer : model_status(404);
}

static bool model_parts_whole(const http_model_scene *scene, const http_received *event) {
    uint64_t parts = (uint64_t)event->path_bytes + event->kid_bytes + event->email_bytes + event->claim_bytes +
                     event->version_bytes + event->method_bytes + event->name_bytes + event->body_bytes;
    return parts == scene->tail_bytes;
}

http_model_answer http_model_received(const http_model_scene *scene, const http_received *event) {
    http_model_answer answer;
    if (scene->time_us == INT64_MIN) return model_status(503);
    if (!scene->complete) return model_declaring();
    answer = model_rows(scene, event->path_bytes, event->verb);
    if (answer.answers) return answer;
    if (answer.serve != 1 || !model_parts_whole(scene, event)) return model_status(500);
    return answer;
}

static const char *model_phrase_of(uint16_t status) {
    for (uint32_t index = 0; index < sizeof model_phrases / sizeof model_phrases[0]; index++) {
        if (model_phrases[index].status == status) return model_phrases[index].phrase;
    }
    return "";
}

static uint32_t model_put(char *out, uint32_t place, const char *text) {
    size_t length = strlen(text);
    if (place + length >= HTTP_MODEL_ROOM) return HTTP_MODEL_ROOM;
    memcpy(out + place, text, length);
    return place + (uint32_t)length;
}

static uint32_t model_put_allow(char *out, uint32_t place, uint8_t allow) {
    bool first = true;
    if ((allow & 0x7F) == 0) return place;
    place = model_put(out, place, "Allow: ");
    for (uint32_t code = 0; code < 7; code++) {
        if (((allow >> code) & 1) == 0) continue;
        place = model_put(out, place, first ? "" : ", ");
        place = model_put(out, place, model_methods[code]);
        first = false;
    }
    return model_put(out, place, "\r\n");
}

uint32_t http_model_bytes(http_model_answer answer, char *out) {
    char digits[4] = {0, 0, 0, 0};
    uint16_t status = answer.status;
    uint32_t place;
    if (status < 200 || status > 599 || status == 204 || status == 304) {
        status = 500;
        answer.allow = 0;
    }
    digits[0] = (char)('0' + status / 100);
    digits[1] = (char)('0' + status / 10 % 10);
    digits[2] = (char)('0' + status % 10);
    place = model_put(out, 0, "HTTP/1.1 ");
    place = model_put(out, place, digits);
    place = model_put(out, place, " ");
    place = model_put(out, place, model_phrase_of(status));
    place = model_put(out, place, "\r\n");
    if (answer.retry) place = model_put(out, place, "Retry-After: 1\r\n");
    place = model_put_allow(out, place, answer.allow);
    return model_put(out, place, "Content-Length: 0\r\nConnection: close\r\n\r\n");
}
