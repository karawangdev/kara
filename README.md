<p align="center">
  <img src="assets/kara-logo.svg" width="430" alt="Kara — KarawangDev Language" />
  <br />
  <sub>Sister languages by <a href="https://github.com/karawangdev">KarawangDev</a>: <b>Kara (<code>.kr</code>)</b> · <a href="https://github.com/karawangdev/wang"><b>Wang (<code>.wg</code>)</b></a></sub>
</p>

# Kara (`.kr`)

[![CI](https://github.com/karawangdev/kara/actions/workflows/ci.yml/badge.svg)](https://github.com/karawangdev/kara/actions/workflows/ci.yml)

A lightweight, offline-first declarative DSL for **industrial automation, agriculture, and edge AI** — compiling one concise rule file to standalone **C99**, **Arduino/ESP32 (`.ino` / `.h`)**, and **IEC 61131-3 PLC Structured Text (`.st`)**.

> **AI-Friendly:** Compact references in [`llms.txt`](llms.txt) and [`SKILL.md`](SKILL.md), plus `outline --json`, `check --json` (with actionable `hint`), and `sim --json`. See [DESIGN.md](DESIGN.md) for language principles and [`CHANGELOG.md`](CHANGELOG.md) for release history.

## Core Features

- **Compile-Time Physical Units** — `Percent` (`%`), `Celsius` (`C`), `Fahrenheit` (`F`), `Bar` (`bar`), `psi`, `Liter` (`L`), `mL`, `Watt` (`W`), `pH`, `Volt` (`V`), `RPM`, `Second` (`s`) checked on every rule and compound `&&`/`||` condition (`K003`).
- **Safety-First Control** — explicit `failsafe` blocks (enforceable with `--strict` / `K007`), duplicate GPIO pin conflict detection (`K006`), hysteresis anti-chattering, and automatic `NaN`/timeout shutdown.
- **Offline Edge AI Gates** — `schema` + `ai_decide` confidence thresholds (`min_confidence`) keep actuators from firing on low-confidence local inference.
- **Multi-Target Hardware Output** — export one `.kr` file to:
  - **Arduino/ESP32 (`.ino`)** — multi-sensor/multi-rule sketches (`gpio`, `dht22`, `bme280`, `modbus`, `pwm`), non-blocking `millis()` timers, ESP32 Watchdog, and Serial JSON telemetry.
  - **Drop-in C/C++ Header (`--header`)** — zero-allocation `kara_rules.h` with per-actuator timers so you can keep **any** Arduino IDE / PlatformIO library (`WiFi.h`, `PubSubClient.h`, `TFT_eSPI.h`, etc.).
  - **PLC Structured Text (`emit-st`)** — IEC 61131-3 `PROGRAM KaraMain` ready for OpenPLC, Codesys, TwinCAT, and TIA Portal.
  - **Native C99 (`build`)** — tiny offline binary with a blackbox ring-buffer, Z-score anomaly detection, and `--json`/`--csv`/`--loop N` telemetry.
- **Built-in Simulator & Topology Graph** — `karac sim [--json]` for hardware-in-the-loop verification and `karac graph` for Mermaid `flowchart LR` diagrams.

## Example

```kara
extern "WiFi.h"
unit Celsius
unit Percent

sensor suhu: Celsius @ bme280(addr: 0x76)
sensor lembab: Percent @ dht22(pin: 4)
actuator kipas: pwm @ gpio(pin: 16)
actuator alarm: relay @ gpio(pin: 17)

rule ventilasi every 15s {
    hysteresis 30
    if suhu > 35C && lembab > 75% {
        kipas.on(for: 120s)
        alarm.on(for: 10s)
    } else {
        kipas.off()
        alarm.off()
    }
} failsafe {
    kipas.off()
    alarm.off()
}
```

## Benchmarks

Measured on Apple Silicon macOS:
- `karac check --strict` / `sim --json` / `emit-ino --header` / `emit-st`: **`2.44–2.48 ms`** median
- Generated `kara_rules.h`: **`1.25 KB`** (zero heap allocation)
- Rule evaluation throughput (`C++ -O3`): **`492.4M evals/sec`** (`50M` evals in `101.54 ms`)
- `karac` compiler binary: **`67.0 KB`**

## Quick Start

Install via Homebrew:

```bash
brew install karawangdev/tap/kara
```

Or build from source:

```bash
make                                    # builds ./karac
make test                               # runs all 34 smoke tests

./karac doctor                          # check cc, git, arduino-cli
./karac init --template=greenhouse      # scaffold starter main.kr
./karac outline --json examples/greenhouse_compound.kr
./karac check --strict --json examples/factory_multi_action.kr
./karac fmt --check examples/factory_bme280.kr
./karac sim --json examples/factory_bme280.kr
./karac graph examples/irigasi_ai.kr    # Mermaid flowchart
./karac emit-ino --header examples/factory_multi_action.kr > kara_rules.h
./karac emit-st examples/greenhouse_compound.kr > app.st
./karac build examples/irigasi_ai.kr -o irigasi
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
| `K007` | Missing `failsafe` block on rule (with `--strict`) |
| `K008` | Unused sensor or actuator declaration (warning) |

## Topology Visualization

Generated directly by `karac graph examples/irigasi_ai.kr`:

```mermaid
flowchart LR
    S_tanah["Sensor: tanah (Percent)"] --> R_irigasi_ai{"Rule: irigasi_ai"}
    R_irigasi_ai --> AI_irigasi_ai["AI Gate: Diagnosa >= 0.85"]
    AI_irigasi_ai -->|OK| A_pompa["Actuator: pompa"]
    AI_irigasi_ai -->|Low Conf| AL_irigasi_ai["ALERT: Manual Check"]
    R_irigasi_ai -.->|Sensor Error| FS_irigasi_ai["FAILSAFE: pompa.off()"]
```

## License

MIT — see [LICENSE](LICENSE).
