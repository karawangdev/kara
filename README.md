# Kara (`.kr`)

A lightweight, offline-first programming language for **industrial automation, agriculture, and edge AI**, transpiling directly to standalone **C99**.

- **Physical Units of Measure** checked at compile time (`Percent`, `Celsius`, etc.)
- **Built-in `failsafe` blocks** for sensor timeout / error safety
- **Single C99 target** — runs on macOS, Linux, Raspberry Pi, ESP32, and STM32 with zero external runtime

See [DESIGN.md](DESIGN.md) for the full language vision.

## Quick Start

```bash
make                        # builds ./karac
make test                   # runs smoke tests (check, build, failsafe)

./karac check examples/irigasi.kr
./karac emit-c examples/irigasi.kr
./karac build examples/irigasi.kr -o irigasi

./irigasi 20                # dry soil -> pompa.on(for: 120s)
./irigasi 60                # moist soil -> pompa.off()
./irigasi err               # sensor failure -> FAILSAFE pompa.off()
```

## Repository Structure

```text
kara/
├── src/
│   └── karac.c             # Kara v0.1 -> C99 compiler
├── examples/
│   └── irigasi.kr          # Smart irrigation example
├── tests/
│   └── smoke.sh            # Automated smoke tests
├── DESIGN.md               # Language design spec
├── Makefile
├── .gitignore
├── LICENSE
└── README.md
```

## License

MIT — see [LICENSE](LICENSE).
