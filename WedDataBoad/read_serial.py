import os
import json
import serial
import time

SERIAL_PORT = os.environ.get("SERIAL_PORT", "COM7")
BAUDRATE = 115200


def main():
    print(f"Opening {SERIAL_PORT} at {BAUDRATE} baud...")

    try:
        ser = serial.Serial(SERIAL_PORT, BAUDRATE, timeout=1)
    except serial.SerialException as e:
        print("Cannot open serial port.")
        print(e)
        return

    print("Serial opened. Waiting for DATA lines...")

    while True:
        try:
            raw_line = ser.readline()

            if not raw_line:
                continue

            line = raw_line.decode("utf-8", errors="ignore").strip()

            if not line:
                continue

            # Chỉ xử lý dòng bắt đầu bằng DATA:
            if not line.startswith("DATA:"):
                print("LOG:", line)
                continue

            json_text = line.replace("DATA:", "", 1)

            try:
                data = json.loads(json_text)
            except json.JSONDecodeError:
                print("Invalid JSON:", json_text)
                continue

            temp = data.get("temp")
            hum = data.get("hum")
            pitch = data.get("pitch")
            roll = data.get("roll")
            warn = data.get("warn")
            tick = data.get("tick")

            print(
                f"Temp={temp} C | Hum={hum}% | "
                f"Pitch={pitch} | Roll={roll} | "
                f"Warn={warn} | Tick={tick}"
            )

        except KeyboardInterrupt:
            print("\nStopped by user.")
            break

        except Exception as e:
            print("Error:", e)
            time.sleep(0.5)

    ser.close()


if __name__ == "__main__":
    main()