"""Host-side parser tests. No serial hardware or running server is required."""
import sys
import json
from unittest.mock import patch
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import server


class MonitorTests(unittest.TestCase):
    def setUp(self):
        self.saved_stamp = server.last_frame_at
        server.last_frame_at = None
        self.saved_data = server.latest_data.copy()
        self.saved_previous = server.previous_warn
        self.saved_history = server.warning_history[:]
        server.previous_warn = None
        server.warning_history = []

    def tearDown(self):
        server.last_frame_at = self.saved_stamp
        server.latest_data.clear()
        server.latest_data.update(self.saved_data)
        server.previous_warn = self.saved_previous
        server.warning_history = self.saved_history

    sample = dict(temp=22.3, hum=70, pitch=-2, roll=36.1, warn=2, tick=1001,
                  reason=8, dht11_data_ok=1, mpu6050_data_ok=1)

    def test_monitor_and_data_keep_separate_clocks(self):
        self.assertTrue(server.parse_frame("DATA:" + json.dumps(self.sample)))
        server.parse_monitor_line("Telemetry 107 OK")
        server.parse_monitor_line("Warn count : 3")
        server.parse_monitor_line("Tick: 1120 ms")
        state = server.get_latest()
        self.assertEqual((state["telemetry_stack"], state["telemetry_alive"]), (107, 1))
        self.assertEqual((state["tick"], state["warn"], state["reason"]), (1001, 2, 8))

    def test_stale_and_recovery(self):
        line = "DATA:" + json.dumps(self.sample)
        with patch.object(server.time, "monotonic", return_value=20.0):
            server.parse_frame(line)
        with patch.object(server.time, "monotonic", return_value=23.1):
            server.parse_monitor_line("Monitor 54 OK")
            self.assertEqual(server.get_latest()["status"], "stale")
            server.parse_frame(line)
            self.assertEqual(server.get_latest()["status"], "ok")

    def test_invalid_frame_cannot_refresh_sample(self):
        before = server.latest_data.copy()
        for value in ([], {}, None, dict(self.sample, temp=float("nan")),
                      dict(self.sample, reason=32), dict(self.sample, tick=-1),
                      dict(self.sample, hum=True), dict(self.sample, pitch="1"),
                      dict(self.sample, mpu6050_data_ok=2)):
            self.assertFalse(server.parse_frame("DATA:" + json.dumps(value)))
        self.assertFalse(server.parse_frame("DATA:{"))
        self.assertIsNone(server.last_frame_at)
        self.assertEqual(server.latest_data, before)

    def test_numeric_monitor_fields(self):
        server.parse_monitor_line('Tick: 1234 ms')
        server.parse_monitor_line('Heap free: 4048 bytes')
        self.assertEqual(server.latest_data['tick'], 1234)
        self.assertEqual(server.latest_data['heap'], 4048)

    def test_task_status(self):
        server.parse_monitor_line('DHT11 88 OK')
        server.parse_monitor_line('MPU6050 62 ERROR')
        self.assertEqual(server.latest_data['dht11_stack'], 88)
        self.assertEqual(server.latest_data['dht11_alive'], 1)
        self.assertEqual(server.latest_data['mpu6050_alive'], 0)

    def test_warning_history_and_limit(self):
        server.update_warning_history(0, '12:00', '25/12/2026')
        server.update_warning_history(12, '12:01', '25/12/2026')
        self.assertEqual(len(server.warning_history), 10)
        self.assertEqual(server.warning_history[0], '12:01 25/12/2026')
        server.update_warning_history(0, '12:02', '25/12/2026')
        self.assertEqual(len(server.warning_history), 10)

    def test_invalid_warning_value(self):
        server.update_warning_history('bad', '12:00', '25/12/2026')
        self.assertIsNone(server.previous_warn)
        self.assertEqual(server.warning_history, [])

    def test_last_alert_and_unrecognized_log(self):
        server.parse_monitor_line('Last alert : none')
        before = server.latest_data.copy()
        server.parse_monitor_line('unrecognized log')
        self.assertEqual(server.latest_data, before)
        self.assertEqual(server.latest_data['last_alert'], 'none')


if __name__ == '__main__':
    unittest.main()