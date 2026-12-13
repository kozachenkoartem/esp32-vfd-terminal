import json
import unittest
from datetime import date, datetime, time, timedelta
from pathlib import Path
from zoneinfo import ZoneInfo


class FreshnessFixtureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.fixtures = json.loads(
            Path(__file__).with_name("freshness-fixtures.json").read_text(encoding="utf-8")
        )

    def test_today_expiry_and_calendar_midnight(self):
        for case in self.fixtures["today_expiry"]:
            with self.subTest(case=case["name"]):
                day = date.fromisoformat(case["today_date"])
                zone = ZoneInfo(case["timezone"])
                next_midnight = datetime.combine(day + timedelta(days=1), time.min, zone)
                self.assertEqual(int(next_midnight.timestamp()), case["next_midnight"])
                self.assertEqual(min(case["cache_expires_at"], case["next_midnight"]),
                                 case["expected_expires_at"])
                if "day_start" in case:
                    start = datetime.combine(day, time.min, zone)
                    self.assertEqual(int(start.timestamp()), case["day_start"])
                    expected_hours = 23 if case["name"] == "dst_spring_23_hours" else 25
                    self.assertEqual(case["next_midnight"] - case["day_start"],
                                     expected_hours * 3600)

    def test_expiry_boundary(self):
        for case in self.fixtures["expiry_boundary"]:
            with self.subTest(case=case["name"]):
                self.assertEqual(case["now"] >= case["expires_at"], case["expired"])

    def test_future_skew_boundary(self):
        for case in self.fixtures["future_skew"]:
            with self.subTest(case=case["name"]):
                self.assertIn(case["field"], ("received_at", "current.valid_at"))
                self.assertEqual(case["value"] <= case["trusted_now"] + 300,
                                 case["within_limit"])
                self.assertEqual(case["expires_at"], 1894711500)


if __name__ == "__main__":
    unittest.main()
