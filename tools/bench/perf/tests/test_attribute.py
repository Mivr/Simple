"""Tests of tools/bench/perf/attribute.py on a raw event file written here (lib/rt/rawfile/README.md)."""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import attribute  # noqa: E402

ENTRIES = """entry 4 4101 56 65448 2 3 http.received
entry 4 4105 32 65472 0 0 call.request_1
entry 1 61440 32 65472 0 1 call.request_1
entry 1 4118 16 65488 0 0 call.reply
entry 4 4122 16 65488 0 1 call.reply
entry 4 4104 24 65480 1 0 http.send
entry 4 4103 16 0 1 0 http.closed
entry 1 4116 8 0 0 0 clock.tick
"""


def padded(length):
    return (length + 7) // 8 * 8


def event(system, kind, seq, cause, length):
    head = struct.pack("<IHHQQq", length, kind, 0, seq, cause, 0)
    size = 48 + padded(length)
    return struct.pack("<IIHBBI", 0, size, system, 1, 0, 0) + head + bytes(size - 48)


def received(system, origin, kind, seq, length):
    head = struct.pack("<IHHQQq", length, kind, 0, seq, 0, 0)
    size = 64 + padded(length)
    return (struct.pack("<IIHBBI", 0, size, system, 2, 0, origin[0]) + struct.pack("<QQ", origin[1], 0) + head +
            bytes(size - 64))


def commit():
    return struct.pack("<IIHBBI", 0, 40, 0, 4, 0, 0) + bytes(24)


def one_call():
    groups = [
        event(4, 4101, 1, 0, 100) + event(4, 4105, 2, 1, 40),
        received(1, (4, 2), 61440, 1, 40) + event(1, 4118, 2, 1, 200),
        received(4, (1, 2), 4122, 3, 200) + event(4, 4104, 4, 3, 230),
        event(4, 4103, 5, 0, 16),
        event(1, 4116, 3, 0, 8),
    ]
    return bytes(64) + b"".join(group + commit() for group in groups)


class AttributeTest(unittest.TestCase):
    def setUp(self):
        self.entries = attribute.parse_entries(ENTRIES)
        self.data = one_call()

    def test_the_parts_of_a_call_sum_to_its_bytes(self):
        calls = attribute.calls_of(self.data, self.entries)
        self.assertEqual(len(calls), 1)
        call = calls[0]
        self.assertAlmostEqual(sum(call["parts"].values()), call["bytes"])
        self.assertAlmostEqual(call["parts"]["commit"], 120.0)
        self.assertEqual(call["records"], 6)
        self.assertEqual(len(call["groups"]), 3)
        self.assertEqual(call["parts"]["origin"], 32)
        self.assertEqual(call["parts"]["tail"], (100 - 56) + (40 - 32) + (40 - 32) + (200 - 16) * 2 + (230 - 24))

    def test_a_close_is_counted_with_the_call(self):
        calls = attribute.calls_of(self.data, self.entries)
        count, close = attribute.closes_of(self.data, self.entries)
        mean = attribute.average(calls, close, count)
        self.assertEqual(count, 1)
        self.assertEqual(mean["groups"], 4)
        self.assertAlmostEqual(mean["bytes"], calls[0]["bytes"] + 64 + 40)
        self.assertEqual(mean["kinds"]["front http.closed"], 104)

    def test_ticks_are_counted_by_system(self):
        ticks, groups, stored = attribute.ticks_of(self.data, self.entries, 64)
        self.assertEqual(ticks["venue"]["records"], 1)
        self.assertAlmostEqual(ticks["venue"]["bytes"], 56 + 40)
        self.assertEqual(groups, 5)
        self.assertEqual(stored, len(self.data) - 64)

    def test_calls_before_the_base_are_left_out(self):
        self.assertEqual(attribute.calls_of(self.data, self.entries, len(self.data)), [])

    def test_a_record_past_the_end_is_refused(self):
        with self.assertRaises(ValueError):
            attribute.records(self.data[:-8])

    def test_a_bad_command_line_is_refused(self):
        self.assertEqual(attribute.main(["idle", "x", "y"]), 2)
        self.assertEqual(attribute.main(["what", "x", "y"]), 2)


if __name__ == "__main__":
    unittest.main()
