# Kara (`.kr`)

A lightweight, offline-first programming language for **industrial automation, agriculture, and edge AI**, transpiling directly to standalone **C99**.

- **Physical Units of Measure** checked at compile time (`Percent`, `Celsius`, `Fahrenheit`, `Bar`, `psi`, `Liter`, `mL`, `Watt`, `pH`, `Volt`, `RPM`, `Second`) — rejects mismatches with `error[K003]`
- **Edge AI `schema` + `ai_decide` confidence gate** (`min_confidence`) — only actuates when local inference is confident; otherwise emits an alert
- **Built-in `failsafe` blocks** for sensor timeout / error safety
- **Telemetry output** (`--json`, `--csv`) built into every compiled binary
- **Single C99 target** — runs on macOS, Linux, Raspberry Pi, ESP32, and STM32 with zero external runtime

See [DESIGN.md](DESIGN.md) for the full language vision.

## Quick Start

```bash
make                                  # builds ./karac (v0.2)
make test                             # runs all 8 smoke tests

./karac check examples/irigasi_ai.kr  # validate units, schemas & rules
./karac check examples/bad_unit.kr    # demonstrates error[K003] unit mismatch
./karac emit-c examples/irigasi_ai.kr # inspect generated C99
./karac build examples/irigasi_ai.kr -o irigasi

./irigasi 20 0.92                     # dry soil, high conf -> pompa.on(for:90s)
./irigasi 20 0.60                     # dry soil, low conf  -> ALERT (manual check)
./irigasi 20 0.92 --json              # JSON telemetry
./irigasi 20 0.92 --csv               # CSV telemetry
./irigasi err                         # sensor failure -> FAILSAFE pompa.off()
```

## Repository Structure

```text
kara/
├── src/
│   └── karac.c               # Kara v0.2 -> C99 compiler
├── examples/
│   ├── irigasi.kr            # Basic smart irrigation
│   ├── irigasi_ai.kr         # Smart irrigation with AI confidence gate
│   └── bad_unit.kr           # Negative test (error[K003] unit mismatch)
├── tests/
│   └── smoke.sh              # 8 automated smoke tests
├── DESIGN.md                 # Language design spec
├── Makefile
├── .gitignore
├── LICENSE
└── README.md
```

## License

MIT — see [LICENSE](LICENSE).
