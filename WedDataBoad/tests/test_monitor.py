"""Host-side parser tests. No serial hardware or running server is required."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import server


class MonitorTests(unittest.TestCase):
    def setUp(self):
        self.saved_data = server.latest_data.copy()
        self.saved_previous = server.previous_warn
        self.saved_history = server.warning_history[:]
        server.previous_warn = None
        server.warning_history = []

    def tearDown(self):
        server.latest_data.clear()
        server.latest_data.update(self.saved_data)
        server.previous_warn = self.saved_previous
        server.warning_history = self.saved_history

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