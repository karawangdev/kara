# Kara (`.kr`) Language Design v0.1

Kara is a lightweight, offline-first programming language for **industrial automation, agriculture, and edge AI**, designed to transpile cleanly to **C99**.

## Core Principles

1. **One Native Target (C99):** No split between a limited native mode and a heavy runtime. Everything targets standalone C99 so it runs on macOS, Linux, Raspberry Pi, ESP32, and STM32.
2. **Physical Units of Measure:** Quantities carry units (`Percent`, `Celsius`, `Bar`, `Liter`, `Second`, `Watt`, `pH`) checked at compile time to prevent catastrophic unit mismatches.
3. **Fail-Safe by Default:** Every control `rule` supports an explicit `failsafe` block triggered when a sensor times out or returns invalid data.
4. **Offline Edge AI:** Structured `schema` decisions with confidence thresholds (`Calibrated[T]`) ensure actuators only fire when local inference is confident.
5. **Zero External Runtime:** Compiled binaries are tiny (~20–50 KB) and run 100% offline.

## Example Syntax

```text
unit Percent
unit Second

sensor tanah: Percent @ modbus(addr: 1, reg: 0x10)
actuator pompa: relay @ gpio(pin: 18)

rule irigasi_pagi every 30s {
    if tanah < 35% {
        pompa.on(for: 120s)
    } else {
        pompa.off()
    }
} failsafe {
    pompa.off()
}
```
