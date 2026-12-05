#include "systems/venue/shared/venue_money/venue_money.h"
#include "tools/dump/new/dump_new.h"

static void print_hour(dump_new_writer *writer, const venue_money_night *night, uint32_t lane, uint32_t hour) {
    const venue_money_hour *record = venue_money_hour_of(night, lane, hour);
    if (record == NULL || (record->receipts == 0 && record->cents == 0)) return;
    dump_new_begin(writer, "money.venue_hour");
    dump_new_signed(writer, "night", night->night);
    dump_new_unsigned(writer, "lane", lane);
    dump_new_unsigned(writer, "hour", hour);
    dump_new_unsigned(writer, "receipts", record->receipts);
    dump_new_signed(writer, "cents", record->cents);
    dump_new_end(writer);
}

static void print_night(dump_new_writer *writer, const venue_money_night *night) {
    dump_new_begin(writer, "money.venue_night");
    dump_new_signed(writer, "night", night->night);
    dump_new_unsigned(writer, "source", night->source);
    dump_new_unsigned(writer, "final", night->final);
    dump_new_end(writer);
    for (uint32_t lane = 0; lane < VENUE_MONEY_LANES; lane++) {
        for (uint32_t hour = 0; hour < VENUE_MONEY_LANE_HOURS; hour++) print_hour(writer, night, lane, hour);
    }
}

static core_str_t bounded(const char *text, uint8_t length, size_t capacity) {
    return (core_str_t){text, length < capacity ? length : capacity};
}

static void print_device(dump_new_writer *writer, const venue_money_device *device) {
    dump_new_begin(writer, "money.venue_device");
    dump_new_unsigned(writer, "device", device->device);
    dump_new_unsigned(writer, "register_kind", device->register_kind);
    dump_new_unsigned(writer, "pos_register", device->pos_register);
    dump_new_signed(writer, "from_day", device->from_day);
    dump_new_signed(writer, "to_day", device->to_day);
    dump_new_unsigned(writer, "vendor", device->vendor);
    dump_new_unsigned(writer, "mirror", device->mirror);
    dump_new_string(writer, "serial", bounded(device->serial, device->serial_len, sizeof device->serial));
    dump_new_string(writer, "memory", bounded(device->memory, device->memory_len, sizeof device->memory));
    dump_new_string(writer, "label", venue_money_device_label(device));
    dump_new_end(writer);
}

void dump_new_money(dump_new_writer *writer) {
    const venue_money_money *money = dump_new_state_of(writer, "venue.money", sizeof(venue_money_money));
    uint32_t devices;
    if (money == NULL) return;
    for (size_t index = 0; index < venue_money_night_count(money) && dump_new_status(writer) == DUMP_NEW_OK; index++) {
        print_night(writer, venue_money_night_at(money, index));
    }
    devices = venue_money_device_count(money);
    for (uint32_t device = 1; device <= devices && dump_new_status(writer) == DUMP_NEW_OK; device++) {
        print_device(writer, venue_money_device_of(money, (uint8_t)device));
    }
    dump_new_begin(writer, "money.venue_counts");
    dump_new_unsigned(writer, "nights", venue_money_night_count(money));
    dump_new_unsigned(writer, "devices", devices);
    dump_new_unsigned(writer, "rejected", money->n_rejected);
    dump_new_end(writer);
}
