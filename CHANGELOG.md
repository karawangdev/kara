# Changelog

All notable changes to **Kara (`.kr`)** are documented in this file.

## [1.1.1] - 2026-12-24
- Fixed `emit-ino --header` (`kara_rules.h`) to track independent per-actuator state and timers (`st-><act>`, `st->off_at_<act>`).
- Added C++ compatibility smoke test (`c++ -O2 -Wall -Wextra`) for generated `kara_rules.h`.

## [1.1.0] - 2026-12-24
- Added multi-action rules (up to 8 actuators per `if`/`else`/`failsafe` block) across `emit-ino` and `emit-st`.
- Added `--strict` check mode and diagnostic `K007` (requires `failsafe` block on every rule).
- Added `examples/factory_multi_action.kr`.

## [1.0.0] - 2026-12-24
- Added `extern "Library.h"` for custom Arduino/ESP32 library includes.
- Added `karac emit-ino --header` to export a zero-allocation, drop-in `kara_rules.h` header compatible with any Arduino IDE / PlatformIO C++ project.

## [0.9.0] - 2026-12-24
- Upgraded `emit-ino` to multi-sensor / multi-rule generation with parsed `addr:`/`reg:`, non-blocking `millis()` timers (`every Xs`, `for: Ys`), `isnan()`/Modbus error failsafe, ESP32 Watchdog (`esp_task_wdt.h`), and Serial JSON telemetry.
- Added `karac emit-st` target generating **IEC 61131-3 Structured Text** (`PROGRAM KaraMain`) for PLCs.
- Added diagnostic `K006` (duplicate GPIO pin conflict).

## [0.8.0] - 2026-12-24
- Added compound `&&`/`||` rule conditions with dual-sensor `K002`/`K003` unit checking.
- Added `/* ... */` block comments and `karac outline [--json]`.
- Added `examples/greenhouse_compound.kr`.

## [0.7.0] - 2026-12-24
- Fixed duplicate `#include <DHT.h>` in `emit-ino` and operator-aware comparisons (`>`, `>=`, `<`, `<=`) in `karac sim`.
- Added `karac check --json`, `karac sim --json`, `karac fmt [--check|--stdout]`.
- Added BME280 (I2C), PWM (`analogWrite`), and Modbus RS485 (`ModbusMaster.h`) drivers in `emit-ino`.
- Added `examples/factory_bme280.kr`, `llms.txt`, `SKILL.md`, and GitHub Actions CI (Linux + macOS).

## [0.5.0] - 2026-12-23
- Added `--loop N` telemetry mode, `karac doctor`, and `examples/greenhouse_dht22.kr`.

## [0.4.0] - 2026-12-23
- Added DHT22 ESP32 driver in `emit-ino` and diagnostic coverage for `K001`–`K005`.
