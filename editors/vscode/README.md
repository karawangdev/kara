# Kara Language (`.kr`)

Syntax highlighting and language configuration for the **Kara** (`.kr`) industrial & IoT automation DSL by [KarawangDev](https://github.com/karawangdev/kara).

## Features
- Declarations: `unit`, `schema`, `sensor`, `actuator`, `rule`
- Safety & scheduling: `every`, `failsafe`, `schedule`, `hysteresis`, `ai_decide`, `min_confidence`
- Physical units & quantities: `35%`, `34C`, `8bar`, `60s`, `06:00-18:00`, hex registers (`0x10`)
- Hardware driver tags: `@modbus`, `@gpio`, `@bme280`, `@dht22`

## Publish (Open VSX)
```sh
npx ovsx publish -p "$OVSX_PAT"
```

## License
AGPL-3.0
