# Original prototype and dashboard

These images document the original graduation-project prototype, not the 31 December 2026 firmware validation. The implemented target is STM32F103C8T6 (64 KiB Flash, 20 KiB SRAM).

| Image | Origin | What it shows |
| --- | --- | --- |
| [Hardware photograph](images/hardware-thesis.png) | Graduation report, Figure 3.3 | STM32 board, DHT11, IMU, LED and buzzer on a breadboard. |
| [Dashboard screenshot](images/dashboard-thesis-2026-06.png) | Graduation report, Figure 4.1 (PC date 19 June 2026) | Sensor readings, warning history and selected RTOS statistics. |

Original image bytes and their SHA-256 checksums are recorded in [SOURCES.json](images/SOURCES.json). The images do not identify a tested Git commit or establish sustained memory headroom, firmware timing, or sensor accuracy. The full graduation report is not included.

For measurements on the release firmware, see [Validation](VALIDATION.md), [DHT11 scheduling measurements](M1-DHT11-VALIDATION.md) and [Algorithms](ALGORITHMS.md).
