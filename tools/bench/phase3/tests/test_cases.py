"""Tests of cases.py: the workloads of port.md 4.9 M2 and M3."""
import unittest

import benchpath  # noqa: F401

import cases


def calls_of(text):
    return [line for line in text.splitlines() if line.startswith("call ")]


class CasesTest(unittest.TestCase):
    def test_w1_is_250_calls_on_125_distinct_reservations(self):
        calls = calls_of(cases.w1_case())
        self.assertEqual(len(calls), 250)
        self.assertEqual(sum(1 for line in calls if " people.update " in line), 125)
        updates = [line for line in calls if " reservations.update " in line]
        self.assertEqual(len(set(line.split('"')[3] for line in updates)), 125)
        self.assertEqual(sum(1 for line in calls if '"email"' in line), 62)
        self.assertEqual(cases.W1_RUNS * len(calls), 100000)

    def test_w2_is_100000_reads_half_people_list(self):
        texts = [cases.w2_case(run) for run in range(cases.W2_RUNS)]
        calls = [line for text in texts for line in calls_of(text)]
        self.assertEqual(len(calls), 100000)
        self.assertEqual(sum(1 for line in calls if " people.list " in line), 50000)

    def test_every_action_is_sampled_1000_times(self):
        for action, runs in cases.SAMPLE_RUNS.items():
            total = sum(cases.sample_cases(action, run)[3] for run in range(runs))
            self.assertEqual(total, cases.SAMPLE_CALLS, action)

    def test_a_sample_and_its_base_differ_only_by_the_sample(self):
        _, sample, base, count = cases.sample_cases("reservations.reinstate", 1)
        self.assertTrue(sample.startswith(base))
        self.assertEqual(len(calls_of(sample)) - len(calls_of(base)), count)

    def test_reservation_ids_are_the_seeds(self):
        self.assertEqual(cases.reservation(1), "01000200-0000-0000-0000-000000000000")
        self.assertEqual(cases.event(0), "00000100-0000-0000-0000-000000000000")

    def test_the_idle_case_runs_an_hour_after_the_base_tick(self):
        self.assertTrue(cases.idle_case(3600).endswith("ticks 3601\n"))
        self.assertTrue(cases.base_case().endswith("ticks 1\n"))


if __name__ == "__main__":
    unittest.main()
