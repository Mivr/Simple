#include "lib/base/core/parse.h"
#include "tools/parity/case/src/case_internal.h"

bool case_read_id(case_reader *reader) {
    core_str_t word;
    if (!case_reader_space(reader, "case needs the id of the case") ||
        !case_reader_bare(reader, "case needs the id of the case", &word) || !case_reader_end(reader)) {
        return false;
    }
    if (!case_id_valid(word)) {
        return case_reader_fail(reader, "the case id is not 1 to 64 bytes of A-Z, a-z, 0-9, _, . and -");
    }
    reader->has_id = true;
    return case_reader_keep(reader, word, &reader->file->case_id);
}

static bool set_clock(case_reader *reader, core_str_t word) {
    bool relative = word.len >= 1 && word.ptr[0] == '+';
    core_str_t digits = relative ? (core_str_t){word.ptr + 1, word.len - 1u} : word;
    uint64_t value;
    uint64_t base = relative ? (uint64_t)reader->clock : 0u;
    if (relative && !reader->clock_set) {
        return case_reader_fail(reader, "at +<seconds> comes before the first at <seconds>");
    }
    if (!core_parse_u64(digits, &value) || value > (uint64_t)CASE_TIME_MAX - base) {
        return case_reader_fail(reader, "the time is not a number of seconds from 0 to 253402300799");
    }
    reader->clock = (int64_t)(base + value);
    reader->clock_set = true;
    return true;
}

bool case_read_at(case_reader *reader) {
    core_str_t word;
    if (!case_reader_space(reader, "at needs a time in seconds") ||
        !case_reader_bare(reader, "at needs a time in seconds", &word) || !case_reader_end(reader)) {
        return false;
    }
    return set_clock(reader, word);
}

bool case_read_ticks(case_reader *reader) {
    core_str_t word;
    uint64_t count;
    case_step *step;
    if (!case_reader_step(reader, CASE_TICKS, &step) || !case_reader_space(reader, "ticks needs a count") ||
        !case_reader_bare(reader, "ticks needs a count", &word) || !case_reader_end(reader)) {
        return false;
    }
    if (!core_parse_u64(word, &count) || count < 1u || count > CASE_TICKS_MAX) {
        return case_reader_fail(reader, "the count of ticks is not 1 to 86400");
    }
    if (count > (uint64_t)(CASE_TIME_MAX - reader->clock)) {
        return case_reader_fail(reader, "the ticks move the clock past 253402300799");
    }
    step->ticks = (uint32_t)count;
    reader->clock += (int64_t)count;
    return true;
}

bool case_read_crash(case_reader *reader) {
    case_step *step;
    return case_reader_step(reader, CASE_CRASH, &step) && case_reader_end(reader);
}

static bool read_service(case_reader *reader, case_answer *answer) {
    core_str_t service;
    core_str_t operation;
    if (!case_reader_space(reader, "answer needs a service, an operation, a status and a body") ||
        !case_reader_bare(reader, "", &service) || !case_reader_space(reader, "answer needs an operation") ||
        !case_reader_bare(reader, "", &operation)) {
        return false;
    }
    if (!case_service_valid(service) || !case_service_valid(operation)) {
        return case_reader_fail(reader, "the service and the operation are not each 1 to 64 bytes of a-z, 0-9, _, . and - "
                                        "starting with a letter or a digit");
    }
    return case_reader_keep(reader, service, &answer->service) && case_reader_keep(reader, operation, &answer->operation);
}

static bool read_body(case_reader *reader, case_answer *answer) {
    core_str_t word;
    if (!case_reader_space(reader, "answer needs a body file or -") || !case_reader_bare(reader, "", &word) ||
        !case_reader_end(reader)) {
        return false;
    }
    if (word.len == 1 && word.ptr[0] == '-') {
        return true;
    }
    if (!case_path_valid(word)) {
        return case_reader_fail(reader, "the body file is not - or a relative path of at most 255 bytes of A-Z, a-z, 0-9, "
                                        "_, ., - and / with no empty, . or .. part");
    }
    return case_reader_keep(reader, word, &answer->body);
}

bool case_read_answer(case_reader *reader) {
    core_str_t word;
    uint64_t status;
    case_step *step;
    if (!case_reader_step(reader, CASE_ANSWER, &step) || !read_service(reader, &step->answer) ||
        !case_reader_space(reader, "answer needs a status") || !case_reader_bare(reader, "", &word)) {
        return false;
    }
    if (!core_parse_u64(word, &status) || status < CASE_STATUS_MIN || status > CASE_STATUS_MAX) {
        return case_reader_fail(reader, "the status is not 100 to 599");
    }
    step->answer.status = (uint32_t)status;
    return read_body(reader, &step->answer);
}

static bool capture_slot(case_reader *reader, core_str_t name, uint32_t *slot) {
    case_file *file = reader->file;
    if (case_slot_of(file, name, slot)) {
        return true;
    }
    if (file->capture_count >= CASE_CAPTURES) {
        return case_reader_fail(reader, "the case captures more than 64 names");
    }
    *slot = file->capture_count;
    if (!case_reader_keep(reader, name, &file->capture_name[*slot])) {
        return false;
    }
    file->capture_count++;
    return true;
}

static bool read_capture_texts(case_reader *reader, case_capture *capture) {
    if (!case_reader_space(reader, "capture needs the text before the value") ||
        !case_reader_word(reader, "", &capture->before) ||
        !case_reader_space(reader, "capture needs the text after the value") ||
        !case_reader_word(reader, "", &capture->after) || !case_reader_end(reader)) {
        return false;
    }
    if (capture->after.len == 0) {
        return case_reader_fail(reader, "the text after the value is empty");
    }
    return true;
}

bool case_read_capture(case_reader *reader) {
    core_str_t name;
    case_step *step;
    if (!case_reader_step(reader, CASE_CAPTURE, &step) || !case_reader_space(reader, "capture needs a name") ||
        !case_reader_bare(reader, "", &name)) {
        return false;
    }
    if (!reader->replied) {
        return case_reader_fail(reader, "a capture comes before any reply");
    }
    if (!case_capture_name_valid(name)) {
        return case_reader_fail(reader, "the capture name is not 1 to 32 bytes of A-Z, 0-9 and _ starting with a letter");
    }
    return read_capture_texts(reader, &step->capture) && capture_slot(reader, name, &step->capture.slot);
}
