# Firmware validation · 30 December 2026

Production firmware tree at `84f19eb`, dashboard at `4125e82`. The instrumented images are separate builds. Board measurements used an STM32F103C8T6, DHT11, MPU6050, ST-Link and CH340 at 115200 8N1. The capture clock is UTC+7. The interval statistics use the MCU tick, so they exclude host scheduling and USB buffering.

## Release image

Keil ARM Compiler 5.06 update 6, build 750. A full rebuild of `MDK-ARM/Project.uvprojx` produced 0 errors and 0 warnings. The programmer verified the image. The map reports 30,444 bytes of code, 1,280 read-only, 292 initialized data and 18,660 zero-initialized. The static SRAM allocation is 18,952 of 20,480 bytes, including the RTOS heap. Runtime heap availability is measured inside that allocation.

Host capture from 20:26:59.692 to 21:13:29.735 (46 min 30 s including reset). The 2,773 DATA frames span device ticks 1,001 to 2,773,001 (46 min 12 s from first frame to last). The host window and MCU span differ. Host timestamps were recorded at the capture boundaries only. The run does not establish absolute clock accuracy or end-to-end latency.

| Observation | Result |
| --- | --- |
| V1 frames replayed through dashboard parser | 2,773 / 2,773 |
| DHT11 valid frames | 2,772 / 2,773, first frame invalid at tick 1,001 |
| MPU6050 valid frames | 2,773 / 2,773 |
| DATA interval in MCU ticks, min / mean / p95 / max | 997 / 1,000 / 1,001 / 1,004 |
| Complete Monitor reports | 554 |
| Minimum-ever free heap | 9,272 bytes |
| Mail allocation, put, free, semaphore and TX failure counters | All zero in the reports |
| Skipped releases, task errors and alarm entries observed | 0 |

| Task | Allocated words | Minimum free words | Minimum free bytes |
| --- | ---: | ---: | ---: |
| DHT11 | 128 | 76 | 304 |
| MPU6050 | 128 | 66 | 264 |
| Evaluator | 258 | 199 | 796 |
| Alert | 128 | 94 | 376 |
| Monitor | 256 | 182 | 728 |
| Telemetry | 256 | 101 | 404 |

Representative first and last frames from the release run

~~~text
DATA:{"temp":0.0,"hum":0.0,"pitch":2.11,"roll":0.95,"warn":0,"tick":1001,"reason":0,"dht11_data_ok":0,"mpu6050_data_ok":1}
DATA:{"temp":22.0,"hum":73.0,"pitch":2.73,"roll":1.06,"warn":0,"tick":2773001,"reason":0,"dht11_data_ok":1,"mpu6050_data_ok":1}
~~~

### How to reproduce

1. Build and flash following the [README](../README.md). Use one serial reader. Start before reset to include the first frame.
2. Record at least 45 minutes with sensors connected. Preserve the raw UART text including diagnostic lines. DATA may appear between Monitor lines.
3. Parse each DATA line as a nine-field V1 object. Inspect validity flags, monotonic tick differences and startup separately. Group Monitor rows by tick and check all six tasks. Percentiles use nearest rank.
4. Compare minimum remaining stack with both 32 words and 20% of each allocation. Check minimum-ever free heap against 1,024 bytes. Inspect mail, semaphore, UART and missed-frame counters and any task errors. This finite run cannot bound worst-case usage.

## Alarm dispatch experiment

On the separate board-test image at `bc0f2e2`, valid motion messages were replaced with alternating 45° and 0° roll every 1.1 seconds. The LED path was enabled and the buzzer muted. The evaluator recorded DWT cycles after identifying a rising edge. The warning task read the cycle counter after the first LED write. The interval includes mail return, semaphore release and task dispatch. Timing was logged after the burst.

| Ordered edges | Clock | Min | Median | p95 | Max |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 100/100 | 64 MHz | 15.6875 µs | 15.8125 µs | 15.8125 µs | 15.8125 µs |

This experiment measures a software path on the MCU with synthetic input. It excludes physical motion, acquisition, filtering, time waiting for evaluation, electrical response and sound. The 230 s run produced 228 DATA frames and 45 Monitor blocks. Lowest Alert stack was 74 words. The final warning count was 100.

## Other checks and limits

- Host tests exercised simultaneous blocking UART callers (60,000 messages), injected transmission failures, snapshot consistency, mail exhaustion, stale readings, tick wrap, hysteresis, simulated I2C errors and synthetic tilt. Host tests cannot establish MCU timing.
- Eight dashboard parser tests and a JavaScript DOM stub covered invalid input, status, visibility and duplicate polling. UART replay used a substitute serial reader. It did not open a second hardware connection.
- The calibration image at `5d52e25` streamed 1,454 raw samples. The first 1,000 were checked at one unlabelled position. Only synthetic data exercised the complete six-face fit. No new calibration constants were applied.
- No external reference angle, independently timed buzzer, forced cable removal or guaranteed hard deadline was evaluated in this session.

The separate `m4-board-tests` branch stores scripts, raw logs and extracted tables under `docs/m4/20261230` and `tests`. The `m4-calibration` branch contains the acquisition instructions. The production tree excludes bench injection and sample streaming.
