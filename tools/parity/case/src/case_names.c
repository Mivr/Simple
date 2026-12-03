#include "tools/parity/case/src/case_internal.h"

static bool lower_letter(char byte) {
    return byte >= 'a' && byte <= 'z';
}

static bool upper_letter(char byte) {
    return byte >= 'A' && byte <= 'Z';
}

static bool digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool all_bytes(core_str_t word, size_t from, bool (*allowed)(char)) {
    for (size_t index = from; index < word.len; index++) {
        if (!allowed(word.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool id_byte(char byte) {
    return lower_letter(byte) || upper_letter(byte) || digit(byte) || byte == '_' || byte == '.' || byte == '-';
}

static bool name_byte(char byte) {
    return lower_letter(byte) || digit(byte) || byte == '_';
}

static bool service_byte(char byte) {
    return name_byte(byte) || byte == '.' || byte == '-';
}

static bool capture_byte(char byte) {
    return upper_letter(byte) || digit(byte) || byte == '_';
}

static bool path_byte(char byte) {
    return id_byte(byte) || byte == '/';
}

bool case_id_valid(core_str_t word) {
    return word.len >= 1 && word.len <= CASE_ID_MAX && all_bytes(word, 0, id_byte);
}

bool case_name_valid(core_str_t word) {
    return word.len >= 1 && word.len <= CASE_NAME_MAX && lower_letter(word.ptr[0]) && all_bytes(word, 1, name_byte);
}

bool case_service_valid(core_str_t word) {
    bool first = word.len >= 1 && (lower_letter(word.ptr[0]) || digit(word.ptr[0]));
    return first && word.len <= CASE_NAME_MAX && all_bytes(word, 1, service_byte);
}

bool case_capture_name_valid(core_str_t word) {
    bool first = word.len >= 1 && upper_letter(word.ptr[0]);
    return first && word.len <= CASE_CAPTURE_NAME_MAX && all_bytes(word, 1, capture_byte);
}

static bool part_valid(core_str_t part) {
    bool dots = part.len == 1 && part.ptr[0] == '.';
    bool two_dots = part.len == 2 && part.ptr[0] == '.' && part.ptr[1] == '.';
    return part.len >= 1 && !dots && !two_dots;
}

bool case_path_valid(core_str_t word) {
    size_t start = 0;
    if (word.len < 1 || word.len > CASE_PATH_MAX || !all_bytes(word, 0, path_byte)) {
        return false;
    }
    for (size_t index = 0; index <= word.len; index++) {
        if (index == word.len || word.ptr[index] == '/') {
            if (!part_valid((core_str_t){word.ptr + start, index - start})) {
                return false;
            }
            start = index + 1u;
        }
    }
    return true;
}
