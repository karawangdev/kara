<p align="center">
  <img src="assets/kara-logo.svg" width="430" alt="Kara — KarawangDev Language" />
  <br />
  <sub>Sister languages by <a href="https://github.com/karawangdev">KarawangDev</a>: <b>Kara (<code>.kr</code>)</b> · <a href="https://github.com/karawangdev/wang"><b>Wang (<code>.wg</code>)</b></a></sub>
</p>

# Kara (`.kr`)

[![CI](https://github.com/karawangdev/kara/actions/workflows/ci.yml/badge.svg)](https://github.com/karawangdev/kara/actions/workflows/ci.yml)

A lightweight, offline-first programming language for **industrial automation, agriculture, and edge AI**, transpiling directly to standalone **C99**, **Arduino/ESP32 (`.ino`)**, and **IEC 61131-3 PLC Structured Text (`.st`)** (`karac v1.0.0`).

> **AI-Friendly:** Compact references in [`llms.txt`](llms.txt) and [`SKILL.md`](SKILL.md), plus `karac check --json` (with actionable `hint`) and `karac sim --json`.

## Features (`v0.7.0`)

- **Physical Units of Measure** (`Percent`, `Celsius`, `Fahrenheit`, `Bar`, `psi`, `Liter`, `mL`, `Watt`, `pH`, `Volt`, `RPM`, `Second`) with compile-time checking (`error[K003]`).
- **Edge AI `schema` + `ai_decide`** confidence gate (`min_confidence`).
- **Built-in `failsafe` blocks** for sensor timeout / error safety.
- **Hardware-in-the-Loop Simulator (`karac sim [--json]`)** with operator-aware hysteresis (`<`, `<=`, `>`, `>=`), anti-chattering, and Z-score anomaly detection.
- **AI-Ready Tooling** — `karac outline [--json]`, `karac check --json` (`K000`–`K005` + `hint`), `karac sim --json`, `karac fmt [--check|--stdout]`, and `karac doctor`.
- **Compound Conditions & Comments** — `if suhu > 35C && lembab > 75%` (both sensors unit-checked with `K002`/`K003` and wired into `karac graph`) plus `/* ... */` block comments.
- **Multi-Target Exporter (`emit-c`, `emit-ino`, `emit-st`, `build`)** — multi-sensor/multi-rule Arduino/ESP32 sketches (**GPIO**, **DHT22**, **BME280** with parsed `addr:`, **Modbus RS485** with parsed `addr:`/`reg:`, **PWM**, non-blocking `millis()` timers, `isnan()` failsafe, ESP32 WDT, Serial JSON telemetry) plus **IEC 61131-3 Structured Text (`emit-st`)** for PLCs (OpenPLC, Codesys, TwinCAT, TIA Portal).
- **Arduino/ESP32 Library Interop (`extern` & `emit-ino --header`)** — pass any Arduino library via `extern "WiFi.h"` or export a drop-in **`kara_rules.h`** header (`karac emit-ino --header app.kr > kara_rules.h`) so your ESP32 project keeps all its existing C++ libraries while Kara enforces units, hysteresis, timers, and `isnan()` failsafe.
- **Offline Blackbox Ring-Buffer** embedded in generated C99 binaries with `--json`, `--csv`, and `--loop N` telemetry modes.
- **Mermaid Topology Generator (`karac graph`)** — `Sensor -> Rule -> AI Gate -> Actuator -> Failsafe`.
- **Project Templates** (`karac init --template=irigasi|greenhouse|plc-factory`).

See [DESIGN.md](DESIGN.md) for the full language vision.

## Quick Start

```bash
make                                    # builds ./karac (v1.0.0)
make test                               # runs all 30 smoke tests

./karac doctor                          # check cc, git, arduino-cli
./karac init --template=greenhouse      # scaffold starter main.kr
./karac check --json examples/irigasi_ai.kr
./karac fmt --check examples/factory_bme280.kr
./karac sim --json examples/factory_bme280.kr
./karac graph examples/irigasi_ai.kr    # emit Mermaid flowchart
./karac emit-ino examples/factory_bme280.kr # emit ESP32 sketch (BME280 + PWM)
./karac build examples/irigasi_ai.kr -o irigasi

./irigasi 20 0.92                       # dry soil, high conf -> pompa.on(for:90s)
./irigasi 20 0.60                       # dry soil, low conf  -> ALERT
./irigasi 20 0.92 --json --loop 3       # JSON telemetry with zscore
./irigasi err                           # sensor failure -> FAILSAFE
```

## Diagnostics

| Code | Meaning |
| :--- | :--- |
| `K000` | Missing or unreadable input file |
| `K001` | Undeclared unit for sensor |
| `K002` | Unknown sensor in rule |
| `K003` | Unit mismatch between sensor and threshold suffix |
| `K004` | Unknown actuator in rule or failsafe |
| `K005` | Undeclared schema in `ai_decide` |
| `K006` | Duplicate GPIO pin conflict across sensors/actuators |

## License

MIT — see [LICENSE](LICENSE).
