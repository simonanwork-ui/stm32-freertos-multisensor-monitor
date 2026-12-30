# Thesis hardware and dashboard evidence

> Historical baseline. See the [current validation report](VALIDATION.md) for the refactored firmware.

Documentation updated on 29 December 2026. Firmware baseline reviewed: `f9b1ce52a23480d5497e9953893c3e46d7d3d254` (25 December 2026).

## Project and board

The graduation project is titled *Nghiên cứu ứng dụng hệ điều hành thời gian thực FreeRTOS trên nền tảng vi điều khiển STM32*. Its task sheet lists 23 February–6 July 2026. On 29 December the author explicitly corrected the previously reported C6T8 board to **STM32F103C8T6**, consistent with the thesis platform description and the Keil target. This is author confirmation, not a new physical inspection by the reviewer.

The C8 device provides 64 KiB Flash and 20 KiB SRAM ([ST product reference](https://www.st.com/en/microcontrollers-microprocessors/stm32f103c8.html)). The recorded December build reserved 18464 bytes of RW-data plus ZI-data; this already includes the statically configured FreeRTOS heap. Recheck a current linker map and runtime headroom when changing the firmware.

## Original report images

Both files below were extracted from embedded PNGs in the privately supplied graduation report. Their bytes were preserved; no values, labels, wiring or chart traces were edited. The complete report, contact pages and signatures are not published.

| File | Source | Directly visible evidence | Boundary |
| --- | --- | --- | --- |
| [Hardware photograph](images/hardware-thesis.png) | Figure 3.3, hardware architecture section | Breadboard assembly with STM32 board, DHT11, IMU module, LED/buzzer and wiring | A photograph of the setup; not electrical or functional validation |
| [Dashboard screenshot](images/dashboard-thesis-2026-06.png) | Figure 4.1, section 4.7.4 | Sensor readings, warning history, heap free and selected task stack/status fields; PC date displayed as 19 June 2026 | One historical captured state; capture date and tested Git revision are not independently established |

The dashboard visibly shows heap free 4040 bytes, but one screenshot does not prove that heap remained constant during a long run. The selected task stack fields are not a measurement of all six application tasks under worst-case load.

## Firmware version boundary

The thesis describes a UART mutex that was created but not used and a 160-byte formatting buffer. The 25 December firmware update applies the UART mutex and uses a 256-byte buffer. Therefore, the thesis figures cannot establish hardware validation of that update. The report's `v1.0-final` label has not been mapped to a verified tested Git revision; no matching release tag is asserted here.

## Validation status

| Level | Status |
| --- | --- |
| Historical thesis prototype and dashboard | Original figures inspected and attached |
| December compiler/linker and host parser checks | Results recorded in [REVIEW.md](REVIEW.md); no new test execution claimed by this documentation-only update |
| December end-to-end hardware retest | Still pending |
| Thesis quantified performance/endurance claims | Not adopted here as independently reproduced measurements |

For a new hardware run, record the exact commit, date, wiring, build/map sizes, procedure and raw artifacts. Cover sensor values, alarm hysteresis, concurrent UART logging/JSON, disconnect/reconnect and stack/heap under load. A UART mutex does not replace a coherent sensor-data snapshot.

## File integrity

The SHA-256 values and original figure mapping are recorded in [images/SOURCES.json](images/SOURCES.json). These identify the published image bytes, not the tested firmware revision.
