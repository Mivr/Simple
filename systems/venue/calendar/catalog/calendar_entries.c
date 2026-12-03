#include "systems/venue/calendar/catalog/calendar_catalog.h"

static const ev_field calendar_put_event_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_put_event, event_id), .count = CALENDAR_ID_BYTES},
    {.name = "start_utc", .scalar = EV_I64, .offset = offsetof(calendar_put_event, start_utc), .count = 1},
    {.name = "end_utc", .scalar = EV_I64, .offset = offsetof(calendar_put_event, end_utc), .count = 1},
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(calendar_put_event, brand), .count = 1},
    {.name = "extra_brands", .scalar = EV_U8, .offset = offsetof(calendar_put_event, extra_brands), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(calendar_put_event, status), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(calendar_put_event, kind), .count = 1},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(calendar_put_event, flags), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_event, reserved),
     .count = 3},
};

static const ev_field calendar_event_set_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_event_set, event_id), .count = CALENDAR_ID_BYTES},
    {.name = "start_utc", .scalar = EV_I64, .offset = offsetof(calendar_event_set, start_utc), .count = 1},
    {.name = "end_utc", .scalar = EV_I64, .offset = offsetof(calendar_event_set, end_utc), .count = 1},
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(calendar_event_set, brand), .count = 1,
     .bounded = true, .low = 1, .high = CALENDAR_BRANDS_MAX},
    {.name = "extra_brands", .scalar = EV_U8, .offset = offsetof(calendar_event_set, extra_brands), .count = 1},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(calendar_event_set, status), .count = 1,
     .bounded = true, .low = 0, .high = CALENDAR_STATUS_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(calendar_event_set, kind), .count = 1,
     .bounded = true, .low = 0, .high = CALENDAR_KIND_MAX},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(calendar_event_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = CALENDAR_FLAGS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_event_set, reserved),
     .count = 3},
};

static const ev_field calendar_event_text_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_put_name, event_id), .count = CALENDAR_ID_BYTES},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(calendar_put_name, text_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_name, reserved),
     .count = 6},
};

static const ev_field calendar_put_brand_fields[] = {
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(calendar_put_brand, brand), .count = 1},
    {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(calendar_put_brand, name_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_BRAND_NAME_MAX},
    {.name = "url_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(calendar_put_brand, url_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_BRAND_URL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_brand, reserved),
     .count = 5},
};

static const ev_field calendar_brand_set_fields[] = {
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(calendar_brand_set, brand), .count = 1,
     .bounded = true, .low = 1, .high = CALENDAR_BRANDS_MAX},
    {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(calendar_brand_set, name_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_BRAND_NAME_MAX},
    {.name = "url_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(calendar_brand_set, url_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_BRAND_URL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_brand_set, reserved),
     .count = 5},
};

static const ev_field calendar_event_id_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_drop_event, event_id), .count = CALENDAR_ID_BYTES},
};

static const ev_field calendar_event_series_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_put_event_series, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "series_id", .scalar = EV_U8, .offset = offsetof(calendar_put_event_series, series_id),
     .count = CALENDAR_ID_BYTES},
};

static const ev_field calendar_series_text_fields[] = {
    {.name = "series_id", .scalar = EV_U8, .offset = offsetof(calendar_put_series, series_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(calendar_put_series, name_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_TEXT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_series, reserved),
     .count = 6},
};

static const ev_field calendar_series_id_fields[] = {
    {.name = "series_id", .scalar = EV_U8, .offset = offsetof(calendar_drop_series, series_id),
     .count = CALENDAR_ID_BYTES},
};

static const ev_field calendar_gap_fields[] = {
    {.name = "after", .scalar = EV_U8, .offset = offsetof(calendar_drop_event_gap, after), .count = CALENDAR_ID_BYTES},
    {.name = "before", .scalar = EV_U8, .offset = offsetof(calendar_drop_event_gap, before), .count = CALENDAR_ID_BYTES},
    {.name = "bounds", .scalar = EV_U8, .offset = offsetof(calendar_drop_event_gap, bounds), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_drop_event_gap, reserved),
     .count = 7},
};

static const ev_field calendar_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(calendar_rejected, subject), .count = CALENDAR_ID_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(calendar_rejected, reason), .count = 1,
     .bounded = true, .low = CALENDAR_REJECTED_FULL, .high = CALENDAR_REJECTED_BAD_SERIES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_rejected, reserved),
     .count = 7},
};

const ev_entry calendar_put_event_entry = {
    .name = "calendar.put_event", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_event),
    .fields = calendar_put_event_fields, .field_count = sizeof calendar_put_event_fields / sizeof calendar_put_event_fields[0]};

const ev_entry calendar_put_name_entry = {
    .name = "calendar.put_name", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_name),
    .fields = calendar_event_text_fields, .field_count = sizeof calendar_event_text_fields / sizeof calendar_event_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_TEXT_MAX};

const ev_entry calendar_put_slug_entry = {
    .name = "calendar.put_slug", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_name),
    .fields = calendar_event_text_fields, .field_count = sizeof calendar_event_text_fields / sizeof calendar_event_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_TEXT_MAX};

const ev_entry calendar_put_brand_entry = {
    .name = "calendar.put_brand", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_brand),
    .fields = calendar_put_brand_fields, .field_count = sizeof calendar_put_brand_fields / sizeof calendar_put_brand_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_BRAND_TEXT_MAX};

const ev_entry calendar_drop_event_entry = {
    .name = "calendar.drop_event", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_drop_event),
    .fields = calendar_event_id_fields, .field_count = sizeof calendar_event_id_fields / sizeof calendar_event_id_fields[0]};

const ev_entry calendar_put_event_series_entry = {
    .name = "calendar.put_event_series", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_event_series),
    .fields = calendar_event_series_fields, .field_count = sizeof calendar_event_series_fields / sizeof calendar_event_series_fields[0]};

const ev_entry calendar_put_series_entry = {
    .name = "calendar.put_series", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_series),
    .fields = calendar_series_text_fields, .field_count = sizeof calendar_series_text_fields / sizeof calendar_series_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_TEXT_MAX};

const ev_entry calendar_drop_series_entry = {
    .name = "calendar.drop_series", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_drop_series),
    .fields = calendar_series_id_fields, .field_count = sizeof calendar_series_id_fields / sizeof calendar_series_id_fields[0]};

const ev_entry calendar_drop_event_gap_entry = {
    .name = "calendar.drop_event_gap", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_drop_event_gap),
    .fields = calendar_gap_fields, .field_count = sizeof calendar_gap_fields / sizeof calendar_gap_fields[0]};

const ev_entry calendar_drop_series_gap_entry = {
    .name = "calendar.drop_series_gap", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_drop_event_gap),
    .fields = calendar_gap_fields, .field_count = sizeof calendar_gap_fields / sizeof calendar_gap_fields[0]};

const ev_entry calendar_event_set_entry = {
    .name = "calendar.event_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_event_set),
    .fields = calendar_event_set_fields, .field_count = sizeof calendar_event_set_fields / sizeof calendar_event_set_fields[0]};

const ev_entry calendar_event_named_entry = {
    .name = "calendar.event_named", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_name),
    .fields = calendar_event_text_fields, .field_count = sizeof calendar_event_text_fields / sizeof calendar_event_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_TEXT_MAX};

const ev_entry calendar_event_slugged_entry = {
    .name = "calendar.event_slugged", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_name),
    .fields = calendar_event_text_fields, .field_count = sizeof calendar_event_text_fields / sizeof calendar_event_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_TEXT_MAX};

const ev_entry calendar_brand_set_entry = {
    .name = "calendar.brand_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_brand_set),
    .fields = calendar_brand_set_fields, .field_count = sizeof calendar_brand_set_fields / sizeof calendar_brand_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_BRAND_TEXT_MAX};

const ev_entry calendar_event_removed_entry = {
    .name = "calendar.event_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_drop_event),
    .fields = calendar_event_id_fields, .field_count = sizeof calendar_event_id_fields / sizeof calendar_event_id_fields[0]};

const ev_entry calendar_rejected_entry = {
    .name = "calendar.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_rejected),
    .fields = calendar_rejected_fields, .field_count = sizeof calendar_rejected_fields / sizeof calendar_rejected_fields[0]};

const ev_entry calendar_event_series_set_entry = {
    .name = "calendar.event_series_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_event_series),
    .fields = calendar_event_series_fields, .field_count = sizeof calendar_event_series_fields / sizeof calendar_event_series_fields[0]};

const ev_entry calendar_series_set_entry = {
    .name = "calendar.series_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_put_series),
    .fields = calendar_series_text_fields, .field_count = sizeof calendar_series_text_fields / sizeof calendar_series_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_TEXT_MAX};

const ev_entry calendar_series_removed_entry = {
    .name = "calendar.series_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(calendar_drop_series),
    .fields = calendar_series_id_fields, .field_count = sizeof calendar_series_id_fields / sizeof calendar_series_id_fields[0]};
