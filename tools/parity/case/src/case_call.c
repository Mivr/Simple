#include <string.h>

#include "tools/parity/case/src/case_internal.h"

static core_str_t rest_of(const case_reader *reader) {
    return (core_str_t){reader->line.ptr + reader->cursor, reader->line.len - reader->cursor};
}

static bool word_follows(core_str_t rest, const char *lead) {
    size_t len = strlen(lead);
    return core_str_starts_with(rest, (core_str_t){lead, len});
}

static bool read_token(case_reader *reader, case_call *call) {
    call->credential = CASE_AS_TOKEN;
    reader->cursor += 6u;
    if (!case_reader_word(reader, "token: needs the name of a fixture token", &call->who)) {
        return false;
    }
    if (call->who.len == 0) {
        return case_reader_fail(reader, "the token name is empty");
    }
    if (call->who.len > CASE_TOKEN_NAME_MAX) {
        return case_reader_fail(reader, "the token name is longer than 512 bytes");
    }
    return true;
}

bool case_read_credential(case_reader *reader, case_call *call) {
    core_str_t rest = rest_of(reader);
    if (rest.len >= 1 && rest.ptr[0] == '-' && (rest.len == 1 || rest.ptr[1] == ' ')) {
        call->credential = CASE_AS_NONE;
        reader->cursor += 1u;
        return true;
    }
    if (word_follows(rest, "token:")) {
        return read_token(reader, call);
    }
    if (word_follows(rest, "raw:")) {
        call->credential = CASE_AS_RAW;
        reader->cursor += 4u;
        return case_reader_word(reader, "raw: needs the text of the header", &call->who);
    }
    return case_reader_fail(reader, "the credential is not -, token:<name> or raw:<text>");
}

static bool keep_tool(case_reader *reader, case_call *call, core_str_t word) {
    call->form = CASE_FORM_OLD_TOOL;
    if (!case_name_valid(word)) {
        return case_reader_fail(reader, "the old tool name is not 1 to 64 bytes of a-z, 0-9 and _ starting with a letter");
    }
    return case_reader_keep(reader, word, &call->tool);
}

static bool read_form(case_reader *reader, case_call *call) {
    core_str_t word;
    core_str_t family;
    core_str_t action;
    if (!case_reader_bare(reader, "call needs a form and arguments", &word)) {
        return false;
    }
    if (!core_str_split_once(word, core_str_from_cstr("."), &family, &action)) {
        return keep_tool(reader, call, word);
    }
    call->form = CASE_FORM_ACTION;
    if (!case_name_valid(family) || !case_name_valid(action)) {
        return case_reader_fail(reader, "the family and the action are not each 1 to 64 bytes of a-z, 0-9 and _ starting "
                                        "with a letter");
    }
    return case_reader_keep(reader, family, &call->family) && case_reader_keep(reader, action, &call->action);
}

static bool names_known(case_reader *reader, core_str_t text) {
    core_str_t name;
    uint32_t slot;
    size_t index = 0;
    while (index < text.len) {
        if (text.ptr[index] != '$') {
            index++;
            continue;
        }
        index += case_dollar(text, index, &name);
        if (name.len > CASE_CAPTURE_NAME_MAX) {
            return case_reader_fail(reader, "a $ name is longer than 32 bytes");
        }
        if (name.len > 0 && !case_slot_of(reader->file, name, &slot)) {
            return case_reader_fail_named(reader, (case_named_text){"$", name, " is not captured by an earlier step"});
        }
    }
    return true;
}

bool case_read_call(case_reader *reader) {
    case_step *step;
    core_str_t arguments;
    if (!case_reader_step(reader, CASE_CALL, &step) ||
        !case_reader_space(reader, "call needs a credential, a form and arguments") ||
        !case_read_credential(reader, &step->call) || !case_reader_space(reader, "call needs a form and arguments") ||
        !read_form(reader, &step->call) || !case_reader_space(reader, "call needs arguments")) {
        return false;
    }
    arguments = rest_of(reader);
    reader->cursor = reader->line.len;
    reader->replied = true;
    return names_known(reader, arguments) && case_reader_keep(reader, arguments, &step->call.arguments);
}

static bool read_listing(case_reader *reader, case_kind kind) {
    case_step *step;
    reader->replied = true;
    if (!case_reader_step(reader, kind, &step)) {
        return false;
    }
    if (reader->cursor == reader->line.len) {
        return true;
    }
    return case_reader_space(reader, "") && case_read_credential(reader, &step->call) && case_reader_end(reader);
}

bool case_read_tools_list(case_reader *reader) {
    return read_listing(reader, CASE_TOOLS_LIST);
}

bool case_read_initialize(case_reader *reader) {
    return read_listing(reader, CASE_INITIALIZE);
}
