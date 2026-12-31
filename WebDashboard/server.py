from pathlib import Path
import os
import json
import re
import threading
import time

import serial
from fastapi import FastAPI
from fastapi.staticfiles import StaticFiles
from fastapi.responses import RedirectResponse
import uvicorn


SERIAL_PORT = os.environ.get("SERIAL_PORT", "COM7")
BAUDRATE = 115200

app = FastAPI()
app.mount("/static", StaticFiles(directory=str(Path(__file__).resolve().parent / "static")), name="static")

latest_data = {
    "temp": None,
    "hum": None,
    "pitch": None,
    "roll": None,
    "warn": None,
    "tick": None,
    "dht11_data_ok": None,
    "mpu6050_data_ok": None,
    "heap": None,

    "dht11_stack": None,
    "mpu6050_stack": None,
    "logger_stack": None,
    "alert_stack": None,
    "monitor_stack": None,
    "telemetry_stack": None,

    "dht11_alive": None,
    "mpu6050_alive": None,
    "logger_alive": None,
    "alert_alive": None,
    "monitor_alive": None,
    "telemetry_alive": None,
    "reason": None,

    "last_alert": None,

    "status": "waiting",
    "pc_time": None,
    "pc_date": None,
    "warning_times": []
}

last_frame_at = None
previous_warn = None
warning_history = []


def update_warning_history(warn_value, now_time, now_date):
    global previous_warn, warning_history

    if warn_value is None:
        return

    try:
        warn_value = int(warn_value)
    except (ValueError, TypeError):
        return

    if previous_warn is None:
        previous_warn = warn_value
        return

    if warn_value > previous_warn:
        diff = warn_value - previous_warn
        event_stamp = f"{now_time} {now_date}"

        for _ in range(min(diff, 10)):
            warning_history.insert(0, event_stamp)

        warning_history = warning_history[:10]

    previous_warn = warn_value


def parse_monitor_line(line):
    """
    Parse text log from STM32 Monitor_task, for example:
    Tick: 3545926 ms
    Heap free: 4048 bytes
    DHT11       88         OK
    MPU6050     62         OK
    Logger      93         OK
    Alert       94         OK
    Monitor     138        OK
    Warn count : 18
    Last alert : 687055 ms ago
    """
    global latest_data

    now_time = time.strftime("%H:%M:%S")
    now_date = time.strftime("%d/%m/%Y")

    tick_match = re.search(r"Tick:\s*(\d+)", line)
    if tick_match:
        if last_frame_at is None:
            latest_data["tick"] = int(tick_match.group(1))
        return

    heap_match = re.search(r"Heap free:\s*(\d+)", line)
    if heap_match:
        latest_data["heap"] = int(heap_match.group(1))
        return

    warn_match = re.search(r"Warn count\s*:\s*(\d+)", line)
    if warn_match:
        warn_value = int(warn_match.group(1))
        if last_frame_at is not None:
            return  # Keep warning counts paired with the reason in DATA.
        latest_data["warn"] = warn_value
        update_warning_history(warn_value, now_time, now_date)
        latest_data["warning_times"] = warning_history
        return

    last_alert_match = re.search(r"Last alert\s*:\s*(.+)", line)
    if last_alert_match:
        latest_data["last_alert"] = last_alert_match.group(1).strip()
        return

    task_names = {
        "DHT11": "dht11",
        "MPU6050": "mpu6050",
        "Logger": "logger",
        "Alert": "alert",
        "Monitor": "monitor",
        "Telemetry": "telemetry"
    }

    parts = line.split()

    if len(parts) >= 3:
        task_name = parts[0]

        if task_name in task_names:
            key = task_names[task_name]

            try:
                stack_left = int(parts[1])
            except ValueError:
                stack_left = None

            alive_text = parts[-1]
            alive_value = 1 if alive_text == "OK" else 0

            latest_data[f"{key}_stack"] = stack_left
            latest_data[f"{key}_alive"] = alive_value
            return


def parse_frame(line):
    """Update a complete V1 sample only. Diagnostics do not refresh its age."""
    global last_frame_at
    if not line.startswith("DATA:"):
        return False
    try:
        data = json.loads(line[5:])
    except (ValueError, RecursionError):
        return False

    measurements = ("temp", "hum", "pitch", "roll")
    counters = ("tick", "warn", "reason", "dht11_data_ok", "mpu6050_data_ok")
    if not isinstance(data, dict) or set(data) != set(measurements + counters):
        return False
    for key in measurements:
        value = data[key]
        if type(value) not in (int, float) or not -3.403e38 <= value <= 3.403e38:
            return False
    for key in counters:
        if type(data[key]) is not int or not 0 <= data[key] <= 0xffffffff:
            return False
    if data["reason"] > 31 or max(data["dht11_data_ok"], data["mpu6050_data_ok"]) > 1:
        return False

    now = time.localtime()
    clock, date = time.strftime("%H:%M:%S", now), time.strftime("%d/%m/%Y", now)
    update_warning_history(data["warn"], clock, date)
    last_frame_at = time.monotonic()
    latest_data.update(data, status="ok", pc_time=clock, pc_date=date,
                       warning_times=warning_history)
    return True


def serial_worker():
    print(f"Opening {SERIAL_PORT} at {BAUDRATE} baud...")
    while True:
        ser = None
        try:
            ser = serial.Serial(SERIAL_PORT, BAUDRATE, timeout=1)
            latest_data["status"] = "waiting"
            while True:
                raw_line = ser.readline()
                if not raw_line:
                    continue
                try:
                    line = raw_line.decode("ascii").strip()
                except UnicodeDecodeError:
                    continue
                if line.startswith("DATA:"):
                    parse_frame(line)
                elif line:
                    parse_monitor_line(line)
        except (serial.SerialException, OSError) as exc:
            latest_data["status"] = "serial_error"
            print("Serial error:", exc)
        finally:
            if ser is not None:
                ser.close()
        time.sleep(2)


@app.on_event("startup")
def startup_event():
    thread = threading.Thread(target=serial_worker, daemon=True)
    thread.start()


@app.get("/")
def home():
    return RedirectResponse(url="/static/index.html")


@app.get("/latest")
def get_latest():
    state = latest_data.copy()
    if (state["status"] == "ok" and last_frame_at is not None
            and time.monotonic() - last_frame_at > 3.0):
        state["status"] = "stale"
    return state


if __name__ == "__main__":
    uvicorn.run(
        app,
        host="127.0.0.1",
        port=8000,
        access_log=False
    )