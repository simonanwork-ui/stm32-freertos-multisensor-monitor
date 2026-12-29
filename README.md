# STM32 FreeRTOS Multisensor Monitor

**Real-time environmental and motion monitoring on STM32F103C8T6**

![C](https://img.shields.io/badge/Language-C-00599C) ![STM32](https://img.shields.io/badge/MCU-STM32F103C8T6-03234B) ![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-00843D) ![UART](https://img.shields.io/badge/UART-115200%208N1-555555)

[Overview](#overview) · [Architecture](#architecture) · [Hardware](#hardware) · [Quick start](#quick-start) · [Validation](#validation)

> **M1 development branch:** DHT11 scheduling/timing improvements and 100/100 hardware transaction result. See [M1 validation and remaining issues](docs/M1-DHT11-VALIDATION.md). Full-system acceptance remains pending.

## Overview

Firmware for a multisensor monitoring system using STM32 HAL and CMSIS-RTOS v1 over FreeRTOS. The MCU acquires temperature, humidity and orientation, evaluates threshold conditions, drives an LED and buzzer, and publishes telemetry over UART.

A companion Python dashboard displays measurements and RTOS diagnostics. For C/POSIX processing on Linux, see the [Linux STM32 Sensor Gateway](https://github.com/simonanwork-ui/linux-stm32-sensor-gateway/tree/gateway-v1).

### Key capabilities

| Component | Implementation |
| --- | --- |
| Environment sensing | DHT11 temperature and humidity with checksum validation |
| Motion sensing | MPU6050 accelerometer and gyroscope over I2C; complementary filtering |
| RTOS communication | Mail queue, binary semaphore, UART mutex and event group |
| Alarm | Temperature and orientation thresholds with hysteresis |
| Telemetry | DATA-prefixed JSON and periodic task/heap diagnostics |
| Visualization | Local Python/FastAPI dashboard |

## Architecture

```mermaid
flowchart LR
    D[DHT11 task] --> Q[Mail queue]
    M[MPU6050 task] --> Q
    Q --> A[Threshold evaluator]
    A --> S[Binary semaphore]
    S --> W[LED and buzzer task]
    D --> V[Latest sensor values]
    M --> V
    V --> T[Telemetry task]
    A --> U[UART mutex]
    T --> U
    R[RTOS monitor] --> U
    U --> P[PC dashboard or Linux gateway]
```

### Task design (published firmware)

| Task | Responsibility | Timing |
| --- | --- | --- |
| `DHT11_data` | Acquire and validate temperature/humidity; publish sample | 1,000 ms delay |
| `MPU6050_data` | I2C acquisition, complementary filter, pitch/roll sample | 20 ms delay |
| `UART_data` | Consume/free mail and evaluate alarm hysteresis | Queue-driven |
| `Warning_task` | Wait for semaphore; pulse LED/buzzer on alarm entry | 10 × 100 ms on/off |
| `Monitor_task` | Report heartbeat, free heap and stack high-water marks | 5 s delay |
| `Telemetry_task` | Emit sensor state as DATA JSON | 1 s delay |

Sensor tasks publish to the 14-element mail queue. Event bits communicate sensor readiness, errors and warning state. The UART mutex serializes formatted transmissions; it does not synchronize shared sensor snapshots. Delays include scheduling and execution overhead and are not hard timing guarantees.

| Alarm condition | Enter | Clear |
| --- | --- | --- |
| Temperature | ≥ 40 °C | ≤ 38 °C |
| Orientation | Absolute pitch or roll ≥ 35° | Both within ±30° |

All clearing conditions must hold. The alarm pulse sequence starts on warning entry.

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

The C8 target has 64 KiB Flash and 20 KiB SRAM; the configured FreeRTOS heap is 15,360 bytes. Verify the actual board, supplies, pull-ups, common ground and adapter logic voltage before connecting. Use a compatible USB-TTL adapter (MCU TX to adapter RX).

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

These original graduation-project images document an earlier firmware baseline. They are not validation of the latest firmware revision. See [evidence notes](docs/EVIDENCE.md).

## Quick start

### 1. Build and flash firmware

1. Clone the repository.
2. Install Keil MDK with ARM Compiler 5.06 update 6, ARM CMSIS 6.2.0 and Keil STM32F1xx DFP 2.4.1.
3. Open `MDK-ARM/Project.uvprojx`, select target `Project`, and rebuild (F7).
4. Check the linker map and memory budget; confirm board and wiring before flashing through ST-Link.
5. Connect a serial terminal at **115200 8N1** to inspect boot messages and telemetry.

### 2. Inspect the local dashboard

Windows PowerShell (replace COM5 with the enumerated port):

```powershell
cd WedDataBoad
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
| warn, reason | Cumulative alarm-entry count; alarm reason bitmask |
| tick | RTOS ticks, configured at 1 kHz |
| dht11_data_ok, mpu6050_data_ok | Sensor validity flags (0 or 1) |

Diagnostic lines are separate from DATA frames. Stack high-water marks are measured in `StackType_t` units, not bytes.

## Validation

| Check | Evidence / status |
| --- | --- |
| Keil firmware build | 0 errors, 0 warnings (25 Dec 2026 recorded build) |
| RAM | 18,464 bytes RW + ZI in recorded build; includes reserved RTOS heap |
| Python parser unit tests | 5 tests passed (25 Dec 2026) |
| Sensor and alarm behavior | Full current-revision hardware acceptance pending |
| Concurrency and resource margins | Open findings in source review |

Run the dashboard tests from the repository root after installing its dependencies:

```sh
python -m unittest discover -s WedDataBoad/tests -v
```

See [source review and hardware acceptance checklist](docs/REVIEW.md) for limitations, including DHT11 timing, coherent shared snapshots, sensor freshness, RTOS resource checks and alarm state ownership. A successful build is not a hardware acceptance result.

## Repository layout

```text
Core/          Application, peripheral initialization, RTOS config
DHT11/         GPIO/timer-based temperature and humidity driver
MPU6050/       I2C driver and complementary filter
UART/          Formatted UART output
Drivers/       STM32 HAL and CMSIS
Middlewares/   FreeRTOS and CMSIS-RTOS wrapper
MDK-ARM/       Keil project and startup files
WedDataBoad/   Python serial reader and FastAPI dashboard
docs/          Evidence, images, source review and validation checklist
```

## Project context

Graduation project: *Nghiên cứu ứng dụng hệ điều hành thời gian thực FreeRTOS trên nền tảng vi điều khiển STM32* (Nguyễn Văn An). Firmware source and thesis-era evidence are maintained separately. The full thesis is not included.

Vendor HAL, CMSIS and FreeRTOS source files retain their original license notices. Generated binaries and machine-specific IDE settings are excluded.
