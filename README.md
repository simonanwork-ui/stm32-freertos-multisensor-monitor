# STM32 FreeRTOS Multisensor Monitor

**Real-time environmental and motion monitoring on STM32F103C8T6**

![C](https://img.shields.io/badge/Language-C-00599C) ![STM32](https://img.shields.io/badge/MCU-STM32F103C8T6-03234B) ![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-00843D) ![UART](https://img.shields.io/badge/UART-115200%208N1-555555)

[Overview](#overview) · [Architecture](#architecture) · [Hardware](#hardware) · [Quick start](#quick-start) · [Validation](#validation)

## Overview

This STM32F103C8T6 project measures temperature, humidity and tilt. Six FreeRTOS tasks acquire sensor readings, evaluate alarm thresholds, drive a local LED and buzzer, and stream data and diagnostics over one UART. A Python dashboard displays the stream. A separate [Linux STM32 Sensor Gateway](https://github.com/simonanwork-ui/linux-stm32-sensor-gateway/tree/gateway-v1) consumes V1 frames in C.

**Start here** · [Build and run](#quick-start) · [Board measurements and limitations](docs/VALIDATION.md) · [Formulas and worked examples](docs/ALGORITHMS.md) · [Task implementation](Core/Src/app_tasks.c) · [State transitions](Core/Inc/sensor_state.h)

## Architecture

~~~mermaid
flowchart LR
  D[DHT11 on PA1] --> DT[DHT task]
  M[MPU6050 on I2C1] --> MT[Motion task]
  DT --> Q[14-block mail queue]
  MT --> Q
  Q --> E[SensorEvaluator]
  E -->|binary semaphore| W[Warning task]
  W --> A[LED and buzzer]
  E -->|publish under mutex| S[Snapshot]
  S --> T[Telemetry task]
  S --> H[Monitor task]
  T -->|V1 JSON| U[UART mutex and USART1]
  H -->|diagnostics| U
  U --> PC[Host]
~~~

A producer owns its allocated block until a successful mail put. A failed put returns the block to the pool. After a successful put the evaluator consumes and frees it. The evaluator is the only writer of the combined sensor state. Consumers copy a snapshot under a short mutex, then format outside that lock. The two readings can have different acquisition times.

A second mutex protects a shared 256-byte formatting buffer through blocking UART transmission. One line is serialized per call. A V1 frame may appear between diagnostic lines. The event group records readiness, sensor and alarm state, and a sticky mail fault.

| Task | Priority | Release or wait | Heartbeat limit | Stack, words |
| --- | --- | --- | ---: | ---: |
| DHT11_data | Normal | 1.5 s startup, 20 ms LOW, 1 s delay after cycle | 3 s | 128 |
| MPU6050_data | High | 20 ms delay after success, 1 s retry after failure | 2.5 s | 128 |
| SensorEvaluator (Logger on UART) | Above normal | Mail arrival or 10 ms timeout | 0.5 s | 258 |
| Warning_task (Alert) | Real time | Binary semaphore or 1 s timeout | 3.5 s | 128 |
| Monitor_task | Normal | 5 s periodic | 7 s | 256 |
| Telemetry_task | Normal | 1 s periodic | 2.5 s | 256 |

The heartbeat checks task progress. Sensor freshness is separate. A DHT11 reading expires after 2,500 ms and an MPU6050 reading after 200 ms. A failed sample also clears validity. The two periodic tasks use an absolute tick schedule. Telemetry skips missed releases. The MPU loop delay excludes acquisition time. Its complementary filter uses elapsed ticks and restarts from acceleration on the first reading or after a gap over 200 ms.

### Supervision and recovery

Monitor checks all six heartbeats every five seconds. It refreshes the independent watchdog only if each task has advanced and is within its heartbeat limit. Failed sensor transactions still count as task progress. The MPU task reports the failure and retries after a delay. A stalled task prevents refresh. The IWDG uses 4,000 counts at LSI divided by 128. Timeout depends on the internal oscillator. The watchdog starts just before scheduling and can reset the board during extended debugger stops.

Monitor reports the boot reset flags, a watchdog reset indicator and a stalled-task bit mask. Bits 0–5 identify tasks in table order. The IMU counters distinguish initialization, gyro, accelerometer and peripheral restart failures. The serial protocol keeps these diagnostics outside DATA.

### Alarm behavior

Temperature activates at 40 °C and clears at or below 38 °C. Each tilt axis activates at ±35° and clears within ±30°. Invalid readings cannot clear a latched alarm. Only a transition from no active reason to at least one reason increments `warn` and wakes the output task. The task produces ten 100 ms on/off pairs. The binary semaphore can hold one pending burst while a burst runs. Additional signals may coalesce.

## Hardware

| Signal | Pin / configuration |
| --- | --- |
| MCU | STM32F103C8T6 (Cortex-M3, 64 MHz configured system clock) |
| DHT11 data | PA1, GPIO input/output |
| MPU6050 SCL / SDA | PB6 / PB7, I2C1 at 100 kHz |
| USART1 TX / RX | PA9 / PA10, 115200 baud, 8N1 |
| Alarm LED | PA5, active high |
| Buzzer | PA7, active low |
| Programmer | ST-Link / SWD |

The C8 target has 64 KiB Flash and 20 KiB SRAM. The configured FreeRTOS heap is 15,360 bytes. Verify the actual board, supplies, pull-ups, common ground and adapter logic voltage before connecting. Use a compatible USB-TTL adapter (MCU TX to adapter RX).

### Prototype and dashboard

<table>
<tr>
<td width="50%"><img src="docs/images/hardware-thesis.png" alt="Assembled STM32 prototype" width="100%"></td>
<td width="50%"><img src="docs/images/dashboard-thesis-2026-06.png" alt="Sensor and RTOS dashboard" width="100%"></td>
</tr>
<tr>
<td align="center">Hardware prototype</td>
<td align="center">PC dashboard (19 June 2026)</td>
</tr>
</table>

These graduation-project images illustrate the original prototype and dashboard. For their provenance, see [prototype images](docs/PROTOTYPE.md); for the current measurements, see the [release validation](docs/VALIDATION.md).

## Quick start

### 1. Build and flash firmware

1. Clone the repository.
2. Install Keil MDK with ARM Compiler 5.06 update 6, ARM CMSIS 6.2.0 and Keil STM32F1xx DFP 2.4.1.
3. Open `MDK-ARM/Project.uvprojx`, select target `Project`, and select Rebuild all target files.
4. Check the linker map and memory budget; confirm board and wiring before flashing through ST-Link.
5. Connect a serial terminal at **115200 8N1** to inspect boot messages and telemetry.

### 2. Inspect the local dashboard

Windows PowerShell (replace COM5 with the enumerated port):

```powershell
cd WebDashboard
python -m venv .venv
.\.venv\Scripts\python -m pip install -r requirements.txt
$env:SERIAL_PORT = "COM5"
.\.venv\Scripts\python server.py
```

Open [http://127.0.0.1:8000](http://127.0.0.1:8000). The `/latest` endpoint returns the latest JSON state. For terminal-only output, use `read_serial.py` instead. On Linux, configure `SERIAL_PORT` to the actual device. Close other serial consumers first.

### 3. UART telemetry V1

Example frame (illustrative):

```text
DATA:{"temp":32.0,"hum":60.0,"pitch":1.25,"roll":-2.00,"warn":0,"tick":1000,"reason":0,"dht11_data_ok":1,"mpu6050_data_ok":1}
```

| Field | Meaning |
| --- | --- |
| temp, hum | Temperature (°C), relative humidity (%) |
| pitch, roll | Orientation angles (degrees) |
| warn, reason | Cumulative alarm-entry count and current alarm reason bitmask |
| tick | RTOS ticks, configured at 1 kHz |
| dht11_data_ok, mpu6050_data_ok | Sensor validity flags (0 or 1) |

The current `reason` mask uses 1 for high temperature, 2/4 for positive/negative pitch, and 8/16 for positive/negative roll. A value may be retained after a fault. Always check the corresponding validity flag. The first frame can precede the first DHT11 sample.

The dashboard distinguishes a connected HTTP server from a fresh UART frame. It marks the stream stale after three seconds without a valid V1 frame and hides invalid readings. The latest monitor rows describe the most recent diagnostic report. Stack high-water marks are minimum remaining 32-bit words since startup. Heap values are bytes.

## Validation

[Validation report](docs/VALIDATION.md) covers the Keil build, board run, watchdog recovery, calibration, timing and host tests. [DHT11 scheduling measurements](docs/M1-DHT11-VALIDATION.md) document the earlier timing experiment and its original samples. The dashboard tests run without a serial adapter after installing its dependencies.

~~~powershell
python -m unittest discover -s WebDashboard/tests -v
~~~

The accelerometer coefficients and stationary gyro offsets belong to the tested module. Refit them in [MPU6050_ApplyCalibration](MPU6050/MPU6050.c) when changing hardware. The complementary filter estimates tilt under gravity. Linear acceleration can distort the result. Absolute angle accuracy remains unverified.

## Repository layout

| Path | Role |
| --- | --- |
| [main.c](Core/Src/main.c) | Cube startup, clock and peripherals |
| [app_tasks.c](Core/Src/app_tasks.c) | Task creation, mail ownership, readiness, health and periodic work |
| [sensor_state.h](Core/Inc/sensor_state.h) | Freshness, alarm thresholds and hysteresis |
| [alarm.c](Core/Src/alarm.c) / [telemetry.c](Core/Src/telemetry.c) | Output pins and V1 framing |
| [DHT11](DHT11) / [MPU6050](MPU6050) / [UART](UART) | Device and transport code |
| [MDK-ARM](MDK-ARM) | Keil project |
| [WebDashboard](WebDashboard) | FastAPI server, browser dashboard and parser tests |

## Project context

Graduation project: *Nghiên cứu ứng dụng hệ điều hành thời gian thực FreeRTOS trên nền tảng vi điều khiển STM32* (Nguyễn Văn An). Firmware source and thesis-era evidence are maintained separately. The full thesis is not included.

Vendor HAL, CMSIS and FreeRTOS source files retain their original license notices. Generated binaries and machine-specific IDE settings are excluded.
