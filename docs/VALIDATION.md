# STM32F103C8T6 validation | 31 December 2026

The board ran the six-task firmware from `9dba842` with the DHT11 and MPU6050 attached. A separate instrumented image provided controlled failures. The [earlier firmware report](M4-BASELINE.md) covers the original memory and dispatch measurements.

## DHT11 scheduling improvement

The earlier M1 board experiment moved the 20 ms DHT11 start pulse outside the scheduler-suspended section. The measured mean duration fell from 24.40 ms to 3.99 ms (83.6% reduction); the final M1 run completed 100/100 DHT11 transactions. See [DHT11 timing measurements and raw captures](M1-DHT11-VALIDATION.md) for the tested revision, method, samples and limits. The M1 measurements are separate from the final dual-sensor run below.

## Continuous release run

Keil rebuilt the Project target with 0 errors and 0 warnings. ST-Link verified the programmed image. The linker reported 31,044 bytes of code, 1,280 bytes of read-only data, 312 bytes of initialized data and 18,688 bytes of zero-initialized data. The static SRAM allocation includes the 15,360-byte RTOS heap.

The host recorded 1920.1 seconds including reset. The device reported ticks 1,001 through 1,908,001. All intervals below use the MCU clock.

| Metric | Observed |
| --- | ---: |
| V1 frames / complete Monitor reports | 1,908 / 381 |
| Valid DHT11 / MPU6050 frames | 1,907 / 1,908 |
| DATA spacing min / mean / p95 / max (ms) | 998 / 1000.000 / 1001 / 1002 |
| Minimum-ever free heap (bytes) | 9,264 |
| DHT / MPU / evaluator minimum free words | 76 / 64 / 192 |
| Alert / Monitor / Telemetry minimum free words | 94 / 180 / 109 |
| Reported watchdog stalls, reboots, mail or TX failures, missed releases | 0 |
| Alarm entries at end | 1 |
| Dashboard and Linux gateway replay | 1,908 frames each |

Each stack retained at least 32 words and 20% of its allocation. The minimum heap exceeded 1,024 bytes. The board was tilted during the run. The first DHT11 acquisition followed the initial DATA frame. This run samples one workload and cannot establish worst-case execution time.

[Selected release frames and final monitor report](T5-excerpts.txt). SHA-256 of the complete local UART log is `c17c743f0132feb88736f0376ea413d8db6b099ff9c88c6fa024c7c2db318118`.

### Method

Start a single UART reader at 115200 8N1 before resetting the board. Capture at least 30 minutes of DATA and Monitor output with both sensors connected. Validate each nine-field frame and use its tick for spacing. Compare sequence numbers between reports and check the watchdog, task health, UART and mail counters. Replay the saved stream with a mock serial reader for the Python dashboard and via paced stdin for the Linux gateway. Check every CSV field and the blanks for invalid readings. Replay verifies parsing and output, and does not measure live USB or Linux serial reliability.

## Watchdog and fault recovery

The instrumented image used the same watchdog policy and a real STM32 IWDG. The test inserted roll values after acquisition, suppressed publication temporarily, forced failed read and initialization outcomes in software, then blocked the MPU task. The buzzer was muted. No cable was removed. See [selected UART lines](T6-excerpts.txt) for the state transitions.

| Approximate MCU time | Input or condition | Observed output |
| --- | --- | --- |
| 3, 5, 7 s | Roll +35°, +32°, +30° | Reason 8, 8, 0. One entry. |
| 9–15 s | Roll −36°, then −31°, publication gap, recovery, level | Reason 16 persisted through invalid frames at 12 and 13 s. Cleared at level. Two entries total. |
| 17–50 s | Injected gyro failure and 33 failed initialization attempts | 34 invalid MPU frames. Retries continued without a reboot. |
| 51 s | Injection stopped | Live I2C readings resumed and the validity flag returned to 1. |
| After 58 s | One deliberate MPU task stall | Mask 2 at 65 and 70 s. No watchdog refresh on those checks. |
| Reboot | Hardware IWDG reset flag set | Tick restarted after 72,001 ms. All 28 recorded post-reset frames had valid MPU data. |

These are observation times from periodic reports. The test establishes one recovery path. It cannot guarantee a hard reset deadline, immunity to every bus fault or an audible alarm.

## Motion processing

The fitted module used 1,000 stationary samples per face. For each axis, the offset equals half the sum of opposite-face means and the scale equals half their difference. A separate six-face capture used 6,000 new readings. The module was repositioned by hand. Each method used the same input for comparison.

| Offline correction | Acceleration vector RMSE against nominal gravity |
| --- | ---: |
| No acceleration correction | 0.13356 g |
| Z only | 0.05625 g |
| All three axes | 0.04324 g |

Vector RMSE is the square root of the mean squared Euclidean error. The reduction of about 68% applies to this static dataset only. It cannot establish angular accuracy. On the MCU, five manually placed poses produced the following means over 1,000 readings each.

| Nominal pose | Pitch | Roll |
| --- | ---: | ---: |
| Level | 0.144° | 0.328° |
| Pitch +90° | 88.522° | −0.181° |
| Pitch −90° | −89.666° | 0.343° |
| Roll +90° | 0.571° | 89.025° |
| Roll −90° | 0.393° | −87.373° |

One pose exceeded the exploratory 2° difference threshold. No independent angle fixture was available. The ±45° cases and dynamic accuracy remain unverified.

A separate timing build used DWT at 64 MHz with interrupts enabled. Each window discarded 300 readings and retained 1,000. The six-axis correction added 11.80 µs per pair on average after subtracting the empty call. Average processing including fusion changed from 55.90 to 68.12 µs. Mean sample spacing changed from 21.003 to 21.006 ms. These windows exclude I2C and do not measure total CPU utilization.

## Host checks

The host suite exercised 60,000 concurrent mock UART transmissions, fault counters, snapshot consistency, exhausted mail pools, failed puts and frees, stale data, tick wrap, I2C errors, calibration reference points and synthetic tilt. Eight dashboard unit tests and a JavaScript DOM stub ran without accessing the serial device. The MCU tests above supply the hardware evidence.
