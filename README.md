<p align="center">
  <img src="assets/logo.svg" width="580" alt="Kara &amp; Wang — KarawangDev Languages" />
  <br />
  <sub>Sister languages by <a href="https://github.com/karawangdev">KarawangDev</a>: <b>Kara (<code>.kr</code>)</b> · <a href="https://github.com/karawangdev/wang"><b>Wang (<code>.wg</code>)</b></a></sub>
</p>

# Kara (`.kr`)

A lightweight, offline-first programming language for **industrial automation, agriculture, and edge AI**, transpiling directly to standalone **C99** and **Arduino/ESP32 (`.ino`)**.

## Features (`v0.3`)

- **Physical Units of Measure** (`Percent`, `Celsius`, `Fahrenheit`, `Bar`, `psi`, `Liter`, `mL`, `Watt`, `pH`, `Volt`, `RPM`, `Second`) with compile-time checking (`error[K003]`)
- **Edge AI `schema` + `ai_decide`** confidence gate (`min_confidence`)
- **Built-in `failsafe` blocks** for sensor timeout / error safety
- **Hardware-in-the-Loop Simulator** (`karac sim`) with **hysteresis** (anti-chattering) & **Z-score anomaly detection**
- **Offline Blackbox Ring-Buffer** embedded in generated C99 binaries
- **Mermaid Topology Generator** (`karac graph`) — `Sensor -> Rule -> AI Gate -> Actuator -> Failsafe`
- **Multi-Target Exporter** (`karac emit-c`, `karac emit-ino` for Arduino/ESP32, `karac build` native binary)
- **Project Templates** (`karac init --template=irigasi|greenhouse|plc-factory`)
- **Telemetry Output** (`--json`, `--csv`) built into every compiled binary

See [DESIGN.md](DESIGN.md) for the full language vision.

## Quick Start

```bash
make                                    # builds ./karac (v0.3)
make test                               # runs all 11 smoke tests

./karac init --template=greenhouse      # scaffold starter main.kr
./karac check examples/irigasi_ai.kr    # validate units, schemas & rules
./karac sim examples/irigasi_ai.kr      # HIL simulation + anomaly detection
./karac graph examples/irigasi_ai.kr    # emit Mermaid flowchart
./karac emit-ino examples/irigasi_ai.kr # emit Arduino/ESP32 sketch
./karac build examples/irigasi_ai.kr -o irigasi

./irigasi 20 0.92                       # dry soil, high conf -> pompa.on(for:90s)
./irigasi 20 0.60                       # dry soil, low conf  -> ALERT
./irigasi 20 0.92 --json                # JSON telemetry with zscore
./irigasi err                           # sensor failure -> FAILSAFE
```

## License

MIT — see [LICENSE](LICENSE).
