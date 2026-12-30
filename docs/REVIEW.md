# Source review and validation

> Historical baseline. See the [current validation report](VALIDATION.md) for the refactored firmware.

Reviewed on 25 December 2026 against the current six-task firmware and the Embedded C Fresher CV.

## Changes in this update

- Publish the current local sensor drivers, six-task firmware and Python dashboard.
- Serialize `mPrint` using the existing CMSIS mutex. Increase its buffer from 160 to 256 bytes and drop oversized formatted lines instead of sending incomplete JSON. UART HAL errors remain unreported.
- Make the dashboard serial port configurable through `SERIAL_PORT`; resolve the static folder relative to the script.
- Remove generated Keil output and user settings from Git tracking while keeping local files and required RTE headers.
- Replace unsupported README claims with the actual task architecture, pin mapping, UART format and run instructions.

## Findings that remain open

1. The latest temperature, humidity, angles and flags are shared `volatile` globals. Telemetry can combine values from different sampling moments. `volatile` does not provide a coherent multi-field snapshot. Add a separate data mutex or a single-owner snapshot queue before claiming synchronized telemetry.
2. DHT11 sampling suspends scheduling around a transaction that includes a 20 ms start delay. Interrupts remain enabled and can affect pulse timing. Measure timing on hardware before claiming deterministic real-time behavior.
3. The complementary filter assumes dt=20 ms despite I2C, scheduling and recovery delays. Use measured elapsed time and verify axis conventions/calibration on hardware.
4. Queue allocation failure is reported, but `osMailPut` results are not checked. RTOS object/thread creation is not comprehensively checked. Add cleanup and fault handling before production use.
5. Alarm evaluation uses the last queued values without a freshness timeout. Sensor loss does not automatically invalidate them. `EVT_WARNING_ACTIVE` is written by both the evaluator and the warning task and may diverge from the evaluator's local state. Define one owner and stale-data behavior.
6. The dashboard has no data-age timeout and uses shared state without a snapshot lock. A connected but silent serial device can leave status showing an old successful sample. Serial handle cleanup on reconnect and input validation need improvement.
7. Historical device-identification issue: on 25 December the target was C8 but the reported board was C6T8. On 29 December the author corrected the board identification to STM32F103C8T6, also named in the supplied thesis. The identification mismatch is resolved by author confirmation; current firmware hardware acceptance remains open. See EVIDENCE.md for provenance.

The bundled CMSIS wrapper returns `osOK` from a successful `osSemaphoreWait`, so the existing warning-task comparison matches this wrapper. It must be rechecked when changing RTOS wrapper versions.

## Hardware acceptance checklist

- Verify chip marking, supply voltages, pull-ups, ST-Link and serial wiring.
- Capture valid DHT11 checksum data and plausible MPU6050 angles.
- Confirm UART JSON parses without truncation or line interleaving while monitor logs are active.
- Cross 40/38 °C and ±35/±30° boundaries and confirm alarm entry, clearing and pulse behavior.
- Disconnect each sensor and inspect error reporting, recovery and stale-data behavior.
- Inspect heap and every task's stack high-water mark under alarm and UART load.

Build results from this update are recorded below after running the installed Keil toolchain. This checklist remains unexecuted on hardware.
## Verified on 25 December 2026

- Full Keil rebuild with ARM Compiler 5.06 update 6 completed with 0 errors and 0 warnings.
- Linked size was 28844 bytes code, 1252 bytes read-only data, 260 bytes initialized data and 18204 bytes zero-initialized data before declaration-only cleanup. Consult the current local build log for final sizes.
- Five Python unittest cases passed for monitor field parsing, task status, warning history limits, invalid warning input and unknown log lines.
- These are build and host-side tests. Sensor acquisition, alarm outputs, UART concurrency and the dashboard's serial connection have not been retested on hardware in this update.

## Documentation update — 29 December 2026

- Correct the board identification to STM32F103C8T6 following the author's explicit confirmation and the supplied thesis.
- Record the graduation-project context and distinguish thesis-era experiments from the 25 December code update.
- Do not promote report measurements to independently reproduced results: several report tables and conclusions require reconciliation and raw captures.
- This update changes documentation only. No firmware, Python implementation or test code is changed. No new hardware run is claimed.
