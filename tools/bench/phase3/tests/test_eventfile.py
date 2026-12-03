"""Tests of eventfile.py: steps, calls and their share of COMMIT records in a new event file, records of an old log."""
import os
import struct
import unittest

from benchpath import PACKAGE

import eventfile

NAMES = {(4, 1): "http.received", (4, 2): "call.request_1", (1, 3): "call.request_1", (1, 4): "call.reply",
         (4, 5): "call.reply", (4, 6): "http.send", (4, 7): "clock.tick"}


def event(system, kind, seq, cause, payload=8):
    size = 48 + payload
    return struct.pack("<IIHBBI", 0, size, system, 1, 0, 0) + struct.pack("<IHHQQq", payload, kind, 0, seq, cause, 0) + \
        bytes(payload)


def received(system, kind, seq, origin):
    size = 64 + 8
    head = struct.pack("<IIHBBI", 0, size, system, 2, 0, origin[0]) + struct.pack("<QQ", origin[1], 0)
    return head + struct.pack("<IHHQQq", 8, kind, 0, seq, 0, 0) + bytes(8)


def commit(records):
    return struct.pack("<IIHBBI", 0, 40, 0, 4, 0, 0) + struct.pack("<IIQQ", 0, records, 0, 0)


def call_file():
    groups = [event(4, 1, 10, 0) + event(4, 2, 11, 10), received(1, 3, 20, (4, 11)) + event(1, 4, 21, 20),
              event(4, 7, 12, 0), received(4, 5, 13, (1, 21)) + event(4, 6, 14, 13)]
    return bytes(64) + b"".join(group + commit(2) for group in groups)


class EventFileTest(unittest.TestCase):
    def test_a_call_runs_from_the_request_to_the_last_send(self):
        calls = eventfile.call_bytes(call_file(), NAMES)
        self.assertEqual(len(calls), 1)
        self.assertAlmostEqual(calls[0], 112 + 128 + 128 + 40 + 40 + 40)

    def test_a_tick_is_not_part_of_a_call(self):
        steps = eventfile.steps_of(eventfile.records(call_file(), NAMES))
        self.assertEqual([step["records"][0]["name"] for step in steps],
                         ["http.received", "call.request_1", "clock.tick", "call.reply"])
        self.assertEqual([step["parent"] for step in steps], [None, 0, None, 1])

    def test_stored_records_count_events_and_received_records(self):
        self.assertEqual(eventfile.stored_records(call_file()), 7)

    def test_the_largest_step_counts_the_bytes_it_emitted(self):
        self.assertEqual(eventfile.largest_steps(call_file(), NAMES), {4: 56, 1: 56})

    def test_a_record_past_the_end_is_refused(self):
        with self.assertRaises(ValueError):
            eventfile.records(call_file()[:-8], NAMES)

    def test_old_records_are_104_bytes_after_a_32_byte_header(self):
        self.assertEqual(eventfile.old_records(bytes(32 + 3 * 104)), 3)
        self.assertEqual(eventfile.old_records(bytes(10)), 0)

    def test_kind_names_come_from_the_plan_lines(self):
        names = eventfile.kind_names("system 1 venue step_bytes 1 inbox_inputs 4 bound 2\nkind 4 4101 http.received\n")
        self.assertEqual(names, {(4, 4101): "http.received"})
        self.assertTrue(os.path.isdir(PACKAGE))


if __name__ == "__main__":
    unittest.main()
