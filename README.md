# STM32 FreeRTOS Multisensor Monitor

Graduation firmware project by Nguyễn Văn An, developed with AI assistance. The firmware reads DHT11 and MPU6050 sensors, evaluates temperature and tilt thresholds, triggers an LED/buzzer, and sends diagnostic logs and JSON telemetry to a PC. The repository also contains a Python dashboard.

The current implementation uses C, STM32 HAL, CMSIS-RTOS v1 over FreeRTOS, GPIO, I2C and UART. It contains six application tasks. Bluetooth, Wi-Fi, SPI and DHT22 support are outside this implementation.

## Architecture

```mermaid
flowchart LR
    D[DHT11 task] --> Q[Mail Queue, 14 samples]
    M[MPU6050 task] --> Q
    Q --> L[UART_data task / threshold evaluation]
    L --> S[Binary semaphore]
    S --> W[Warning task / LED and buzzer]
    D --> V[Latest sensor values]
    M --> V
    V --> T[Telemetry task]
    L --> U[Mutex-protected UART output]
    T --> U
    R[Monitor task] --> U
    U --> P[PC serial reader / dashboard]
```

| Task | Behavior |
| --- | --- |
| DHT11_data | Reads temperature/humidity, validates checksum, publishes a sample, then delays 1000 ms |
| MPU6050_data | Reads acceleration/gyro through I2C, applies a complementary filter and publishes pitch/roll, then delays 20 ms |
| UART_data | Consumes and frees mail, maintains its own latest sample, evaluates hysteresis and releases the alarm semaphore |
| Warning_task | Waits for the semaphore, then pulses LED and buzzer ten times with 100 ms on/off delays |
| Monitor_task | Prints heartbeat checks, free heap and stack high-water marks every 5 s |
| Telemetry_task | Sends a DATA-prefixed JSON line every 1 s |

Event group bits report sensor success/errors, queue allocation errors, readiness and warning state. `mPrint` uses a shared mutex to serialize UART transmissions. The mutex does not protect the shared sensor values. All task intervals include execution time and can be extended by blocking calls.

Temperature activates an alarm at >=40 °C and clears at <=38 °C. Tilt activates at an absolute pitch or roll of >=35° and clears when both are within ±30°. All clearing conditions must hold. An alarm pulse sequence starts on entry into the warning state, rather than repeating continuously while above the threshold.

## Hardware and pin mapping

The project board is **STM32F103C8T6**, confirmed by the author on 29 December 2026 and identified in the supplied graduation thesis. This corrects the earlier C6T8 board report. The Keil project targets STM32F103C8, Cortex-M3, with a 64 MHz system clock derived from HSI/2 and PLL x16. The C8 device provides 64 KiB Flash and 20 KiB SRAM; the configured FreeRTOS heap is 15360 bytes. The previously recorded build used 18464 bytes of RW-data plus ZI-data; that figure already includes the statically reserved RTOS heap. Check the current linker map and runtime stack/heap margins before programming. This hardware identification correction does not establish a new hardware test of the 25 December firmware.

| Signal | Pin / configuration |
| --- | --- |
| DHT11 data | PA1, driver switches GPIO between output and input |
| MPU6050 SCL / SDA | PB6 / PB7, I2C1 at 100 kHz |
| USART1 TX / RX | PA9 / PA10, 115200 baud, 8 data bits, no parity, 1 stop bit |
| Alarm LED | PA5, active high |
| Buzzer control | PA7, active low |
| Programming | ST-Link through SWD |

Use suitable pull-ups, module supplies and common ground. Cross MCU TX to the USB-UART RX. Confirm adapter voltage compatibility and the board wiring before connecting. ST-Link does not automatically provide a serial bridge on every model.

## Firmware build

1. Clone this repository.
2. Install Keil MDK, ARM Compiler 5.06 update 6, ARM CMSIS 6.2.0 and Keil STM32F1xx DFP 2.4.1, matching the project configuration.
3. Open `MDK-ARM/Project.uvprojx`, select target `Project`, then rebuild with F7.
4. Check build size against the actual device. Configure ST-Link and download only after confirming the chip and pin mapping.
5. Open a serial terminal at 115200 8N1 to inspect boot messages and telemetry. Close the terminal before using the Python reader or dashboard.

Generated objects, HEX images and machine-specific IDE settings are excluded from source control. Vendor HAL/CMSIS/FreeRTOS files retain their original license notices. No blanket MIT license is asserted for the repository.

## PC dashboard

The existing folder name `WedDataBoad` is retained. Python 3 and the packages in `requirements.txt` are required.

```powershell
cd WedDataBoad
python -m venv .venv
.\.venv\Scripts\python -m pip install -r requirements.txt
$env:SERIAL_PORT = "COM7"
.\.venv\Scripts\python server.py
```

Open http://127.0.0.1:8000 for the dashboard or http://127.0.0.1:8000/latest for the latest JSON state. The service binds to the local computer. To print data without the dashboard, run `read_serial.py` instead. On Linux set `SERIAL_PORT` to the actual serial device, such as `/dev/ttyUSB0`. Run only one serial consumer at a time.

Example firmware output follows. This is an illustrative format, not a recorded hardware test.

```text
DATA:{"temp":32.0,"hum":60.0,"pitch":1.25,"roll":-2.00,"warn":0,"tick":1000,"reason":0,"dht11_data_ok":1,"mpu6050_data_ok":1}
```

`warn` is the cumulative warning-entry count. `reason` is a bitmask recorded on alarm entry. `tick` is the RTOS tick count, configured at 1000 Hz. Separate text monitor lines carry heap, task stack and heartbeat information. Stack high-water marks are in `StackType_t` units, not bytes.

## Review and validation status

See [docs/REVIEW.md](docs/REVIEW.md) for the source review, remaining limitations and hardware test checklist. A successful build establishes compiler/linker consistency. It does not establish correct sensor timing, electrical wiring, scheduling under load or end-to-end hardware behavior.

The separate Linux Sensor Data Logger described in the CV is an in-progress C learning project and is not included here. The Python dashboard in this repository is a different application.

## Graduation thesis and hardware evidence

This firmware is associated with the author's graduation project, *Nghiên cứu ứng dụng hệ điều hành thời gian thực FreeRTOS trên nền tảng vi điều khiển STM32*. The supplied thesis lists a project period of 23 February to 6 July 2026. The public repository was updated separately on 25 December 2026.

The thesis describes hardware experiments for an earlier firmware baseline. In particular, it states that the UART mutex was created but not used, whereas the 25 December update serializes UART output with that mutex. Historical report material must therefore not be presented as a retest of the latest commit.

Two original images were extracted from the supplied graduation report without changing their contents. The hardware photograph documents the assembled prototype; the dashboard screenshot displays a PC date of 19 June 2026. These are historical thesis materials, not a retest of the December firmware.

![Thesis-era STM32 prototype with DHT11, MPU6050, LED and buzzer](docs/images/hardware-thesis.png)

*Hardware setup reproduced from thesis Figure 3.3. The chip model is author-confirmed as STM32F103C8T6; this photograph is not used as an independent chip-marking inspection.*

![Historical STM32 FreeRTOS dashboard screenshot displaying 19 June 2026](docs/images/dashboard-thesis-2026-06.png)

*Dashboard reproduced from thesis Figure 4.1. This single captured state shows sensor values, warning history, heap and selected task stack fields. It does not establish test duration, accuracy or acceptance of the 25 December changes.*

See [Evidence provenance and validation boundaries](docs/EVIDENCE.md) for source references and the retest boundary. The full thesis and its personal cover sheets are not published here.

## Repository layout

```text
Core/                  Application, peripheral initialization and FreeRTOS config
DHT11/                 GPIO/timer-based DHT11 driver
MPU6050/               I2C driver and complementary filter
UART/                  Formatted UART output
Drivers/               STM32 HAL and CMSIS device files
Middlewares/           FreeRTOS and CMSIS-RTOS wrapper
MDK-ARM/               Keil project, startup and required RTE files
WedDataBoad/            Python serial reader and FastAPI dashboard
docs/                  Review findings and validation checklist
```
## Host tests

Run Python unittest discovery with "python -m unittest discover -s WedDataBoad/tests -v" from the repository root after installing the dashboard dependencies. No serial device is needed for these tests.
