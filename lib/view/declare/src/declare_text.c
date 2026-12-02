#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/declare/src/declare_internal.h"

bool declare_text_valid(const char *text, size_t length) {
    const unsigned char *bytes = (const unsigned char *)text;
    size_t place = 0;
    while (place < length) {
        size_t sequence = bytes[place] == 0 ? 0 : json_utf8_seq_len(bytes + place, length - place);
        if (sequence == 0) return false;
        place += sequence;
    }
    return true;
}

static unsigned declare_fields_present(const declare_view *view) {
    unsigned present = view->order != 0 ? DECLARE_HAS_ORDER : 0;
    present |= view->annotations != 0 ? DECLARE_HAS_ANNOTATIONS : 0;
    present |= view->has_directory != 0 ? DECLARE_HAS_DIRECTORY : 0;
    present |= view->verbs != 0 ? DECLARE_HAS_VERBS : 0;
    present |= view->serve != 0 ? DECLARE_HAS_SERVE : 0;
    return present;
}

static bool declare_annotations_valid(uint8_t annotations) {
    return annotations == DECLARE_READ_ONLY || (annotations | DECLARE_WRITE_FLAGS) == DECLARE_WRITE_FLAGS;
}

bool declare_fields_allowed(const declare_kind *kind, const declare_view *view) {
    return (declare_fields_present(view) | kind->fields) == kind->fields && declare_annotations_valid(view->annotations) &&
           view->has_directory <= DECLARE_DIRECTORY_ALL;
}

static size_t declare_measure(const char *text, size_t cap) {
    size_t length = 0;
    if (text == NULL) return 0;
    while (length <= cap && text[length] != '\0') length++;
    return length;
}

static bool declare_take_texts(const declare_gathered *gathered, const declare_kind *kind, declare_view *view) {
    for (uint8_t index = 0; index < kind->text_count; index++) {
        const char *text = gathered->texts[index];
        size_t length = declare_measure(text, kind->caps[index]);
        if (length > kind->caps[index] || !declare_text_valid(text, length)) return false;
        view->texts[index] = (core_str_t){length == 0 ? NULL : text, length};
    }
    return true;
}

declare_problem declare_prepare(const declare_table *table, declare_ref ref, declare_view *view) {
    declare_gathered gathered;
    const declare_kind *kind = declare_kind_of(ref.row_kind);
    *view = (declare_view){0};
    if (table == NULL || kind == NULL || !declare_gather(table, ref, &gathered)) return DECLARE_E_COUNT;
    *view = gathered.view;
    if (!declare_take_texts(&gathered, kind, view)) return DECLARE_E_TEXT;
    if (!gathered.reserved_clear || !declare_fields_allowed(kind, view)) return DECLARE_E_WIRE;
    return DECLARE_FINE;
}

uint32_t declare_view_bytes(const declare_view *view) {
    uint32_t total = DECLARE_HEADER_BYTES;
    for (uint8_t index = 0; index < DECLARE_TEXTS; index++) total += (uint32_t)view->texts[index].len;
    return total;
}
