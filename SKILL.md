---
name: kara-lang
description: Write, validate, simulate, format, and transpile Kara (.kr) industrial/IoT rules with karac v1.1.0.
---

# Kara (.kr) Coding Skill

Read `llms.txt` for the unit table and hardware specs.

## 1-Turn Agent Loop
1. Inspect cheaply with `karac outline --json file.kr`; write clean `.kr` with explicit `unit`, `sensor`, `actuator`, `rule` (supports `&&`/`||` compound conditions), and `failsafe`.
2. Validate with structured diagnostics:
   ```sh
   karac check --json path/to/file.kr
   ```
3. Fix strictly by `code` + `line` + `hint`:
   - `K001` declare `unit <Name>`
   - `K002` declare `sensor <name>: <Unit> @ ...`
   - `K003` match threshold suffix (`%`, `C`, `bar`, etc.) to sensor unit
   - `K004` declare `actuator <name>: relay|pwm @ gpio(pin: N)`
   - `K005` declare `schema <Name>`
   - `K006` assign unique GPIO pins to sensors and actuators
   - `K007` add a `failsafe` block to every rule when using `--strict`
4. Format and simulate:
   ```sh
   karac fmt path/to/file.kr && karac sim --json path/to/file.kr
   ```
5. Export target: `karac emit-ino file.kr` (ESP32/Arduino), `karac emit-ino --header file.kr > kara_rules.h` (use alongside any Arduino C++ library), `karac emit-st file.kr` (PLC IEC 61131-3), or `karac build file.kr -o out` (native C99).
