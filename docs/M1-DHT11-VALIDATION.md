# M1 — DHT11 scheduling and timing validation

**Board:** STM32F103C8T6, UART 115200 8N1 via USB-UART, SWD flashing and verify. Session 29–30 December 2026 (Vietnam local time). Tested firmware: [e80e4e2](https://github.com/simonanwork-ui/stm32-freertos-multisensor-monitor/tree/e80e4e22ad1403947be894f0f963c73594706585). These archived measurements describe the M1 timing experiment, not the current release.

## Changes

- Separate the DHT11 start pulse from the timing-sensitive response and byte read. The 20 ms RTOS delay executes outside the scheduler-suspended section.
- Add DWT cycle-counter measurements for LOW duration (T1) and GPIO input transition (T2), and distinguish response, byte, checksum and range errors.
- Keep PA1 idle high at boot and wait 1.5 s before the first sample.
- Reduce individual MPU6050 I2C transaction timeout from 50 ms to 5 ms, separately bound the BUSY check at 2 ms, and wait 1 s before retrying failed initialization/recovery.
- Preserve the nine-field UART DATA V1 format.

## Recorded results

| Measurement | Before final recovery change (100 samples) | Final run (100 samples) |
| --- | ---: | ---: |
| Successful DHT11 transactions | 92/100 | 100/100 |
| Failed | 8 | 0 |
| T1 min (ms) | 19.263 | 19.997 |
| T1 max (ms) | 91.490 | 21.649 |
| T1 mean (ms) | 23.567 | 20.014 |
| Successful read mean in scheduler-suspended section (ms) | 4.00 | 3.99 |

Earlier baseline measurement, with the start delay inside the scheduler-suspended section: 24.40 ms mean, compared with 3.99 ms final observed mean (~83.6% reduction). The final 100 transactions are consecutive, starting at sample 1. The serial telemetry stream includes 102 DATA frames, 101 with DHT validity true (one startup frame before the first completed read), and 0 with MPU validity true. The separate sampling results are not the same denominator as the periodic telemetry frames.

Keil build: 0 errors, 0 warnings. Linked Code 29,204 B, RO-data 1,252 B, RW-data 272 B, ZI-data 18,200 B. SWD download verified successfully. The output includes data from the attached board, not a simulated sample. Build log and flash log originals are retained locally; this summary intentionally excludes machine identifiers and licensing information.

## Evidence

- [Original baseline read-duration samples](m1-evidence/M1-baseline-20261229-samples.txt)
- [Intermediate read-duration samples](m1-evidence/M1-after-20261230-samples.txt)
- [Before final recovery change — 100 samples](m1-evidence/M1-Timing32-20261230-samples.csv)
- [Final run — 100 samples](m1-evidence/M1-idle-20261230-samples.csv)
- [Final UART capture](m1-evidence/M1-idle-20261230-uart.log)

## Measurement scope and subsequent validation

The timing measurement uses the millisecond-resolution HAL tick during the scheduler-suspended read section; it does not measure IRQ masking or establish a worst-case bound. During M1, the DHT11 stack high-water mark reached zero and the MPU6050 was not valid. Those observations are specific to the historical M1 firmware. The later release run recorded a minimum DHT11 stack high-water mark of 76 words, 1,907/1,908 valid DHT11 frames and 1,908/1,908 valid MPU6050 frames. See [release validation](VALIDATION.md) for the tested firmware, watchdog and fault-recovery results and remaining limitations.
