#include <stddef.h>

#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/view/caller/src/caller_internal.h"

static const char reader_name[] = "Invoice reader";

static char lower_ascii(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter;
}

bool caller_email_equal(core_str_t left, core_str_t right) {
    if (left.len != right.len || !caller_text_readable(left) || !caller_text_readable(right)) {
        return false;
    }
    for (size_t place = 0; place < left.len; place++) {
        if (lower_ascii(left.ptr[place]) != lower_ascii(right.ptr[place])) {
            return false;
        }
    }
    return true;
}

bool caller_email_reserved(core_str_t email, core_str_t service_email) {
    return caller_email_equal(email, service_email);
}

static core_str_t local_part(core_str_t email) {
    for (size_t place = email.len; place > 0; place--) {
        if (email.ptr[place - 1u] == '@') {
            return (core_str_t){email.ptr, place - 1u};
        }
    }
    return email;
}

bool caller_name(core_str_t email, bool reader, core_buf_t *name) {
    core_str_t text = {reader_name, sizeof reader_name - 1u};
    if (name == NULL || core_buf_overflow(name)) {
        return false;
    }
    if (!reader) {
        if (!caller_text_readable(email)) {
            return false;
        }
        text = local_part(email);
    }
    if (text.len > CALLER_NAME_MAX) {
        return false;
    }
    core_buf_put_str(name, text);
    return !core_buf_overflow(name);
}
