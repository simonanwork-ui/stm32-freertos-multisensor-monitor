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

    "dht11_alive": None,
    "mpu6050_alive": None,
    "logger_alive": None,
    "alert_alive": None,
    "monitor_alive": None,

    "last_alert": None,

    "status": "waiting",
    "pc_time": None,
    "pc_date": None,
    "warning_times": []
}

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

        for _ in range(diff):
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
        latest_data["tick"] = int(tick_match.group(1))
        return

    heap_match = re.search(r"Heap free:\s*(\d+)", line)
    if heap_match:
        latest_data["heap"] = int(heap_match.group(1))
        return

    warn_match = re.search(r"Warn count\s*:\s*(\d+)", line)
    if warn_match:
        warn_value = int(warn_match.group(1))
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
        "Monitor": "monitor"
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


def serial_worker():
    global latest_data

    print(f"Opening {SERIAL_PORT} at {BAUDRATE} baud...")

    while True:
        try:
            ser = serial.Serial(SERIAL_PORT, BAUDRATE, timeout=1)
            print("Serial opened. Waiting for STM32 data...")

            while True:
                raw_line = ser.readline()

                if not raw_line:
                    continue

                line = raw_line.decode("utf-8", errors="ignore").strip()

                if not line:
                    continue

                now_time = time.strftime("%H:%M:%S")
                now_date = time.strftime("%d/%m/%Y")

                latest_data["pc_time"] = now_time
                latest_data["pc_date"] = now_date

                if not line.startswith("DATA:"):
                    parse_monitor_line(line)
                    continue

                json_text = line.replace("DATA:", "", 1)

                try:
                    data = json.loads(json_text)
                except json.JSONDecodeError:
                    continue

                warn_value = data.get("warn")

                try:
                    warn_value = int(warn_value) if warn_value is not None else None
                except (ValueError, TypeError):
                    warn_value = None

                update_warning_history(warn_value, now_time, now_date)

                latest_data.update({
                    "temp": data.get("temp"),
                    "hum": data.get("hum"),
                    "pitch": data.get("pitch"),
                    "roll": data.get("roll"),
                    "warn": warn_value,
                    "tick": data.get("tick", latest_data.get("tick")),
                    "heap": data.get("heap", latest_data.get("heap")),
                    "dht11_data_ok": data.get("dht11_data_ok", latest_data.get("dht11_data_ok")),
                    "mpu6050_data_ok": data.get("mpu6050_data_ok", latest_data.get("mpu6050_data_ok")),
                    "dht11_alive": data.get("dht11_alive", latest_data.get("dht11_alive")),
                    "mpu6050_alive": data.get("mpu6050_alive", latest_data.get("mpu6050_alive")),
                    "logger_alive": data.get("logger_alive", latest_data.get("logger_alive")),
                    "alert_alive": data.get("alert_alive", latest_data.get("alert_alive")),
                    "monitor_alive": data.get("monitor_alive", latest_data.get("monitor_alive")),

                    "status": "ok",
                    "pc_time": now_time,
                    "pc_date": now_date,
                    "warning_times": warning_history
                })

        except serial.SerialException as e:
            latest_data["status"] = "serial_error"
            print("Serial error:", e)
            print("Retrying in 2 seconds...")
            time.sleep(2)

        except Exception as e:
            latest_data["status"] = "error"
            print("Error:", e)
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
    return latest_data


if __name__ == "__main__":
    uvicorn.run(
        app,
        host="127.0.0.1",
        port=8000,
        access_log=False
    )