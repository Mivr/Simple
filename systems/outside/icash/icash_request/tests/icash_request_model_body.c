#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/hmac/hmac.h"
#include "systems/outside/icash/icash_request/tests/icash_request_model.h"

enum { TAG_BYTES = 32, DAY_S = 86400, LOCAL_BYTES = 19, LAST_DAY = 84005, NUMBER_ROOM = 24, MESSAGE_ROOM = 64 };

static const char *const names[] = {"login", "get-sale-items", "operations-list", "operations-list", "operations-list",
                                    "get-operation", "add-sale-item", "update-sale-item", "get-sale-item-groups",
                                    "add-sale-item-group", "add-sale-item-group"};

static const uint8_t blobs[] = {0, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0};

static void raw(model_writer *writer, const char *bytes, size_t len) {
    model_request *request = writer->request;
    if (writer->overflow || len > sizeof request->body - 1 - request->len) {
        writer->overflow = true;
        return;
    }
    memcpy(request->body + request->len, bytes, len);
    request->len += len;
}

void icash_request_model_text(model_writer *writer, const char *value) { raw(writer, value, strlen(value)); }

static bool unreserved(unsigned char byte) {
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return true;
    return byte == '-' || byte == '.' || byte == '_' || byte == '~';
}

static void encoded(model_writer *writer, const char *bytes, size_t len) {
    static const char digits[] = "0123456789ABCDEF";
    for (size_t place = 0; place < len; place++) {
        unsigned char byte = (unsigned char)bytes[place];
        char three[3] = {'%', digits[byte >> 4], digits[byte & 15]};
        if (unreserved(byte)) raw(writer, (const char *)&bytes[place], 1);
        else raw(writer, three, 3);
    }
}

static size_t digits_of(uint64_t value, bool negative, char room[NUMBER_ROOM]) {
    char reversed[NUMBER_ROOM];
    size_t count = 0;
    size_t length = 0;
    do {
        reversed[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    if (negative) room[length++] = '-';
    while (count > 0) room[length++] = reversed[--count];
    room[length] = '\0';
    return length;
}

void model_number(model_writer *writer, uint64_t value, bool negative) {
    char room[NUMBER_ROOM];
    size_t length = digits_of(value, negative, room);
    raw(writer, room, length);
}

void model_field_text(model_writer *writer, const char *name, const char *value, size_t len) {
    icash_request_model_text(writer, "&");
    icash_request_model_text(writer, name);
    icash_request_model_text(writer, "=");
    encoded(writer, value, len);
}

void model_field_number(model_writer *writer, const char *name, uint64_t value) {
    icash_request_model_text(writer, "&");
    icash_request_model_text(writer, name);
    icash_request_model_text(writer, "=");
    model_number(writer, value, false);
}

static void signature(model_writer *writer, int64_t nonce) {
    static const char hex[] = "0123456789ABCDEF";
    char message[MESSAGE_ROOM];
    char nonce_text[NUMBER_ROOM];
    uint8_t tag[TAG_BYTES];
    char out[2 * TAG_BYTES];
    (void)digits_of((uint64_t)nonce, false, nonce_text);
    message[0] = '\0';
    strcat(message, nonce_text);
    strcat(message, "4711k3y");
    if (!hmac_sha256((const uint8_t *)"s3cret", 6, (const uint8_t *)message, strlen(message), tag)) writer->overflow = true;
    for (size_t place = 0; place < TAG_BYTES; place++) {
        out[2 * place] = hex[tag[place] >> 4];
        out[2 * place + 1] = hex[tag[place] & 15];
    }
    icash_request_model_text(writer, "api_key=k3y&nonce=");
    icash_request_model_text(writer, nonce_text);
    icash_request_model_text(writer, "&signature=");
    raw(writer, out, sizeof out);
}

bool icash_request_model_local(int64_t utc, char out[LOCAL_BYTES]) {
    int32_t day;
    int64_t second;
    if (utc <= 0 || utc >= (int64_t)LAST_DAY * DAY_S) return false;
    day = eutime_local_day(utc, 7200);
    second = utc + eutime_offset_s(utc, 7200) - (int64_t)day * DAY_S;
    if (second < 0 || second >= DAY_S || eutime_day_to_text(day, out, LOCAL_BYTES) != 10) return false;
    out[10] = ' ';
    out[11] = (char)('0' + second / 36000);
    out[12] = (char)('0' + second / 3600 % 10);
    out[13] = ':';
    out[14] = (char)('0' + second / 600 % 6);
    out[15] = (char)('0' + second / 60 % 10);
    out[16] = ':';
    out[17] = (char)('0' + second % 60 / 10);
    out[18] = (char)('0' + second % 10);
    return true;
}

static bool next_nonce(int64_t last, int64_t now, int64_t *nonce) {
    if (last < now) *nonce = now;
    else if (last == INT64_MAX) return false;
    else *nonce = last + 1;
    return true;
}

bool icash_request_model_build(const model_session *model, const outside_money_money *money, const outcall_go *outgoing,
                 model_request *request) {
    model_writer writer = {.request = request};
    icash_arg arg;
    int64_t nonce = 0;
    memcpy(&arg, outgoing->arg, sizeof arg);
    memset(request, 0, sizeof *request);
    if (model_kind_of(model, outgoing) != MODEL_SEND || !next_nonce(model->nonce, arg.now_utc, &nonce)) return false;
    request->method_name = names[outgoing->operation];
    request->blob = blobs[outgoing->operation] != 0;
    request->capture = outgoing->operation == 0;
    signature(&writer, nonce);
    if (outgoing->operation == 0) {
        icash_request_model_text(&writer, "&WareHouseID=4711&UserID=27");
        return !writer.overflow;
    }
    icash_request_model_text(&writer, "&ses=0a1b2c3d4e5f60718293a4b5c6d7e8f9");
    return model_fields(&writer, money, outgoing->operation, &arg) && !writer.overflow;
}
