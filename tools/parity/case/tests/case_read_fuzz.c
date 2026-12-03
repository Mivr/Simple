#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/parity/case/case.h"
#include "tools/parity/case/casecmp.h"

enum { WHY_BYTES = 1024, LINE_BYTES = 5242880, SCRATCH_BYTES = 1048576, JOIN_BYTES = 1048576, SEED_COUNT = 9, SIDES = 4 };

static const char *const seeds[SEED_COUNT] = {
    "# invented\ncase people-basic\nat 1767225600\ninitialize\ntools/list token:reader@example.com\n"
    "call token:a@example.com people.list {}\ncapture P_ID \"person \" \":\"\ncall - list_people {\"person\":$P_ID}\n"
    "ticks 3\nanswer icash items.pull 200 bodies/items.json\nat +10\ncrash\ncall raw:garbage people.add {\"n\":\"$$ $5\"}\n",
    "case c\nat 1\ncall raw:\"a b\\\\\\\"\\n\\r\\t\\x00\\xFf\" x {}\ncall raw:\"\" x {}\n",
    "case c\nat 1\ninitialize\ncapture A \"\" x\ncapture B \"\\n\" \" \"\ncall - x {\"a\":$A,\"b\":$B}\n",
    "case c\nat 253402300799\nticks 1\n",
    "case c\nat 1\ncall - x {$A}\n",
    "case c\nat 1\nanswer s o 200 ../x\n",
    "case c1 step 2\nold 2 1 Refused: no.\nnew 2 1 Refused: nope.\n\ncase c1 dump people\nold people 2 Bob\nnew p 2\n",
    "case c1 step 1\nold 1 0 a\nnew 1 0 b\n",
    "case c\nat 1\ncrash\r\n",
};

static const char split_seed[] = "case c1\n1 0 a\n2 1 b\n\0case c1\n1 0 a\n2 1 c\n\0people 1\n\0people 2\n";

static case_file fuzz_file;
static case_values values;
static casecmp_accepted accepted;
static char why_memory[WHY_BYTES];
static char line_memory[LINE_BYTES];
static char report_memory[LINE_BYTES];
static char scratch_memory[SCRATCH_BYTES];
static char join_memory[JOIN_BYTES];
static bool seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool span_inside(case_span span) {
    return span.offset <= fuzz_file.text_len && span.len <= fuzz_file.text_len - span.offset;
}

static bool printable(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if ((byte < 0x20u && byte != '\n') || byte == 0x7Fu) {
            return false;
        }
    }
    return true;
}

static void check_spans(const case_step *step) {
    const case_span spans[] = {step->call.who,         step->call.family,      step->call.action,
                               step->call.tool,        step->call.arguments,   step->answer.service,
                               step->answer.operation, step->answer.body,      step->capture.before,
                               step->capture.after};
    require(step->call.credential <= CASE_AS_RAW && step->call.form <= CASE_FORM_OLD_TOOL);
    for (size_t index = 0; index < sizeof spans / sizeof spans[0]; index++) {
        require(span_inside(spans[index]));
    }
}

static void check_step(const case_step *step) {
    bool answer_ok = step->answer.status >= CASE_STATUS_MIN && step->answer.status <= CASE_STATUS_MAX;
    bool capture_ok = step->capture.slot < fuzz_file.capture_count && step->capture.after.len > 0;
    require(step->kind >= CASE_CALL && step->kind <= CASE_INITIALIZE && step->line >= 1u);
    require(step->time >= 0 && step->time <= CASE_TIME_MAX && step->ticks <= CASE_TICKS_MAX);
    require(step->kind != CASE_TICKS || step->ticks >= 1u);
    require(step->kind != CASE_ANSWER || answer_ok);
    require(step->kind != CASE_CAPTURE || capture_ok);
    check_spans(step);
}

static void run_step(uint32_t index, core_str_t reply, core_buf_t *lines) {
    const case_step *step = &fuzz_file.step[index];
    core_buf_t scratch;
    if (step->kind == CASE_CAPTURE) {
        bool taken = case_capture_take(&fuzz_file, index, reply, &values);
        uint32_t len = values.len[step->capture.slot];
        require(taken ? len >= 1u && len <= CASE_CAPTURE_VALUE_MAX : len == 0u);
        require(memchr(values.value[step->capture.slot], '\n', len) == NULL);
    }
    if (step->kind == CASE_CALL) {
        require(core_buf_init(&scratch, scratch_memory, sizeof scratch_memory));
        require(case_substitute(&fuzz_file, &values, step->call.arguments, &scratch) || core_buf_overflow(&scratch));
    }
    case_put_line(lines, index + 1u, (index & 1u) != 0, case_text(&fuzz_file, step->call.arguments));
}

static void compare_with_itself(core_buf_t *lines) {
    core_buf_t report;
    casecmp_counts counts;
    core_str_t text = core_buf_str(lines);
    casecmp_input input = {case_text(&fuzz_file, fuzz_file.case_id), {text, text}, {text, text}};
    require(core_buf_init(&report, report_memory, sizeof report_memory));
    accepted.count = 0;
    require(casecmp_run(&input, &accepted, &counts, &report) == CASECMP_PASS);
    require(counts.differing == 0 && counts.accepted == 0 && counts.equal == fuzz_file.step_count * 2u + 1u);
}

static void run_case(core_str_t bytes) {
    core_buf_t why;
    core_buf_t lines;
    require(core_buf_init(&why, why_memory, sizeof why_memory));
    if (case_read(&fuzz_file, bytes, &why) != CASE_OK) {
        require(fuzz_file.step_count == 0 && fuzz_file.text_len == 0 && core_buf_len(&why) > 0);
        require(printable(core_buf_str(&why)));
        return;
    }
    require(core_buf_len(&why) == 0 && fuzz_file.step_count >= 1u && fuzz_file.step_count <= CASE_STEPS);
    require(fuzz_file.text_len <= bytes.len && fuzz_file.capture_count <= CASE_CAPTURES);
    require(core_buf_init(&lines, line_memory, sizeof line_memory));
    case_values_clear(&values);
    case_put_head(&lines, case_text(&fuzz_file, fuzz_file.case_id));
    for (uint32_t index = 0; index < fuzz_file.step_count; index++) {
        check_step(&fuzz_file.step[index]);
        run_step(index, bytes, &lines);
    }
    require(!core_buf_overflow(&lines) && printable(core_buf_str(&lines)));
    compare_with_itself(&lines);
}

static void split_sides(core_str_t bytes, core_str_t sides[SIDES]) {
    size_t start = 0;
    for (int index = 0; index < SIDES; index++) {
        const char *zero = start < bytes.len ? memchr(bytes.ptr + start, '\0', bytes.len - start) : NULL;
        size_t end = zero == NULL || index == SIDES - 1 ? bytes.len : (size_t)(zero - bytes.ptr);
        sides[index] = start < bytes.len ? (core_str_t){bytes.ptr + start, end - start} : (core_str_t){NULL, 0};
        start = end + 1u;
    }
}

static void run_compare(core_str_t bytes) {
    core_buf_t report;
    core_str_t sides[SIDES];
    casecmp_counts counts;
    casecmp_verdict verdict;
    require(core_buf_init(&report, report_memory, sizeof report_memory));
    if (casecmp_read(&accepted, bytes, &report) != CASE_OK) {
        require(accepted.count == 0);
        accepted.count = 0;
    }
    require(accepted.count <= CASECMP_ENTRIES);
    split_sides(bytes, sides);
    require(core_buf_init(&report, report_memory, sizeof report_memory));
    verdict = casecmp_run(&(casecmp_input){core_str_from_cstr("c1"), {sides[0], sides[1]}, {sides[2], sides[3]}},
                          &accepted, &counts, &report);
    require(verdict == (counts.differing == 0 ? CASECMP_PASS : CASECMP_FAIL));
    require(counts.accepted <= accepted.count && !core_buf_overflow(&report));
}

static void run_after_a_seed(core_str_t bytes) {
    core_str_t seed;
    if (bytes.len < 1u) {
        return;
    }
    seed = core_str_from_cstr(seeds[(unsigned char)bytes.ptr[0] % SEED_COUNT]);
    if (seed.len + bytes.len - 1u > JOIN_BYTES) {
        return;
    }
    memcpy(join_memory, seed.ptr, seed.len);
    memcpy(join_memory + seed.len, bytes.ptr + 1, bytes.len - 1u);
    run_case((core_str_t){join_memory, seed.len + bytes.len - 1u});
    run_compare((core_str_t){join_memory, seed.len + bytes.len - 1u});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t bytes = {(const char *)data, size};
    if (!seeded) {
        for (size_t index = 0; index < SEED_COUNT; index++) {
            run_case(core_str_from_cstr(seeds[index]));
            run_compare(core_str_from_cstr(seeds[index]));
        }
        run_compare((core_str_t){split_seed, sizeof split_seed - 1u});
        seeded = true;
    }
    run_case(bytes);
    run_compare(bytes);
    run_after_a_seed(bytes);
    return 0;
}
