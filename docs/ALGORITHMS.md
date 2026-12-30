# Motion, timing and watchdog calculations

[Validation results](VALIDATION.md) · [MPU6050 driver](../MPU6050/MPU6050.c) · [Task scheduling and supervision](../Core/Src/app_tasks.c)

## From register pairs to physical units

The MPU6050 uses the ±2 g and ±250 °/s ranges. For each axis combine the high and low bytes as a signed 16-bit two's-complement count. The firmware keeps the original counts available and overwrites the physical-unit variables on every new reading.

~~~text
count = int16((high << 8) | low)
a[i] = accel_count[i] / 16384       (g)
w[i] = gyro_count[i] / 131          (degrees per second)
~~~

## Six stationary faces

For each axis i in X, Y, Z, collect 1,000 readings with its positive direction upward and 1,000 with its negative direction upward. Let m+ and m− be that axis's two means in g. For the gyro, average its stationary mean across all six faces. Each face has the same sample count.

~~~text
m[i,face] = sum(a[i,j] for j in face) / 1000
offset[i] = (m[i,+] + m[i,-]) / 2
scale[i]  = (m[i,+] - m[i,-]) / 2
bias[i]   = sum(mean(w[i] on face) for all six faces) / 6
A[i]      = (a[i] - offset[i]) / scale[i]
G[i]      = w[i] - bias[i]
~~~

Scale is the measured half-span relative to 1 g. Check the direction and a nonzero span before fitting. The following constants use the rounded calibration means from the tested module.

| Axis | Offset (g) | Scale | Gyro bias (°/s) |
| --- | ---: | ---: | ---: |
| X | 0.031135 | 0.995285 | 2.008915 |
| Y | −0.008540 | 0.995620 | 0.103275 |
| Z | 0.117945 | 1.010325 | −1.348880 |

For example, the Z means of +1.12827 and −0.89238 g give an offset of 0.117945 g and a scale of 1.010325. The fit assumes independent axes. Remounting, temperature and hand placement can change the result.

## Tilt and elapsed time

The task calls `MPU6050_ApplyCalibration()` once after both reads succeed. The angle names follow UART V1. Pitch uses positive Y acceleration and the X gyro. Roll uses negative X acceleration and the Y gyro. The code uses 57.2958 as the radians-to-degrees factor.

~~~text
accPitch = atan2(AY, sqrt(AX² + AZ²)) * 57.2958
accRoll  = atan2(-AX, sqrt(AY² + AZ²)) * 57.2958
elapsedMs = ((tick[k] - tick[k-1]) mod 2^32) * portTICK_PERIOD_MS
dt = elapsedMs / 1000
~~~

The tick rate is 1 kHz. The timestamp follows the successful read pair. Unsigned subtraction handles a tick wrap. The first pair after startup or a read failure uses elapsedMs = 0. For zero elapsed time or a gap over 200 ms, set pitch and roll directly to the accelerometer angles and skip integration. Otherwise, with time constant τ = 0.98 s, apply the following recurrence using seconds and degrees.

~~~text
alpha    = τ / (τ + dt)
pitch[k] = alpha * (pitch[k-1] + GX * dt) + (1 - alpha) * accPitch
roll[k]  = alpha * (roll[k-1]  + GY * dt) + (1 - alpha) * accRoll
~~~

At 20 ms, alpha is 0.98. The 20 ms task delay follows acquisition, so actual intervals can be longer. The estimate assumes gravity dominates linear acceleration. It cannot determine yaw or distinguish all inverted orientations.

## Independent watchdog

The IWDG starts in software before scheduling. Prescaler register 5 selects division by 128. The reload value is 3999. Each successful refresh restarts the countdown.

~~~text
timeout_s = (RLR + 1) * prescaler / f_LSI_Hz = 512000 / f_LSI_Hz
~~~

| LSI frequency | Countdown from refresh |
| ---: | ---: |
| 60 kHz | 8.53 s |
| 40 kHz typical | 12.80 s |
| 30 kHz | 17.07 s |

The range follows [ST's STM32F103x8/B datasheet, Table 25](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf#page=55) under its stated characterization conditions. The LSI was not measured on this board. The shortest calculated countdown leaves about 3.53 s beyond the normal 5 s check interval. A missed check can therefore matter. Time from a task fault to reboot depends on the last refresh and the time when the supervisor detects stale progress.

For each task, the supervisor tests whether it started, its heartbeat tick changed since the previous check, and its unsigned age is within the [task limit](../README.md#architecture). A failed check sets bit i in the stall mask. Only a zero mask refreshes the watchdog. An offline sensor may still make progress through retries. A blocked Monitor cannot refresh the IWDG. The boot code saves the reset flags before clearing them.

In [T6](T6-excerpts.txt) the board and watchdog were physical. Firmware supplied synthetic tilt inputs, withheld messages, injected read and initialization failures and deliberately stalled the MPU task. The 34 invalid MPU frames during retries did not cause a reboot. The later stall set mask 2 and the next boot reported the IWDG flag. This exercise did not measure physical disconnection or acoustic response.

## Error and processing cost

For each of 6,000 new static samples, the nominal gravity vector has one component of +1 or −1 g and two zero components. Let e be the measured vector minus the nominal vector. For stationary gyros, the reference is zero. Each method uses the same samples.

~~~text
vector_RMSE = sqrt(sum(ex² + ey² + ez²) / N)
reduction_percent = 100 * (baseline - corrected) / baseline
acceleration = 100 * (0.133561 - 0.043235) / 0.133561 = 67.63%
gyro rate    = 100 * (2.532420 - 1.411516) / 2.532420 = 44.26%
~~~

The two results measure vector errors in g and °/s respectively. Absolute angle accuracy needs a separate mechanical reference. For the five manually positioned poses, the reported difference is the absolute value of the mean angle minus the nominal angle.

T4 used two consecutive windows in a single 64 MHz build with interrupts enabled. Each window skipped 300 initial pairs and retained 1,000. The first timed an empty call and fusion, the second timed calibration and fusion. The DWT counter was sampled before the call, after it and after fusion.

~~~text
elapsed_us = ((end_cycles - start_cycles) mod 2^32) / 64
net_calibration_us = 12.01934375 - 0.21875 = 11.80059375
processing_change = 100 * (68.1168125 - 55.90346875) / 55.90346875 = 21.85%
calibration_share = 100 * 11.80059375 / 21006 = 0.0562% of a sample interval
~~~

The two percentages have different denominators. The processing window excludes I2C and UART. The 21,006 µs denominator is the mean calibrated start-to-start interval. Interrupts can contribute elapsed cycles. Neither percentage measures total MCU utilization. For a percentile p in the validation tables, sort N intervals and take the one-based rank ceil(p × N / 100).
