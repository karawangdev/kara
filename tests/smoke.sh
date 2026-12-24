#!/bin/sh
set -eu

echo "[1/27] karac --version..."
./karac --version | grep -q "karac 0.9.0"

echo "[2/27] karac check examples/irigasi_ai.kr..."
./karac check examples/irigasi_ai.kr | grep -q "OK:"

echo "[3/27] Testing K003 unit mismatch rejects bad_unit.kr..."
if ./karac check examples/bad_unit.kr 2>&1 | grep -q "K003"; then
    echo "K003 unit mismatch verified!"
else
    exit 1
fi

echo "[4/27] karac build examples/irigasi_ai.kr -o irigasi..."
./karac build examples/irigasi_ai.kr -o irigasi

echo "[5/27] Testing dry soil (20%, conf 0.92) triggers pompa.on..."
./irigasi 20 0.92 | grep -q "pompa.on"

echo "[6/27] Testing low AI confidence (20%, conf 0.60) triggers ALERT..."
./irigasi 20 0.60 | grep -q "ALERT"

echo "[7/27] Testing --json (with zscore) and --csv telemetry..."
./irigasi 20 0.92 --json | grep -q '"zscore":'
./irigasi 20 0.92 --csv | grep -q "irigasi_ai,tanah,20.0,0.92,ok"

echo "[8/27] Testing FAILSAFE on sensor error..."
if ./irigasi err | grep -q "FAILSAFE"; then
    echo "FAILSAFE verified!"
else
    exit 1
fi

echo "[9/27] Testing karac sim (HIL + anomaly Z-score + failsafe)..."
./karac sim examples/irigasi_ai.kr | grep -q "ANOMALY"

echo "[10/27] Testing karac graph (Mermaid topology)..."
./karac graph examples/irigasi_ai.kr | grep -q "flowchart LR"

echo "[11/27] Testing karac emit-ino (Arduino/ESP32 target)..."
./karac emit-ino examples/irigasi_ai.kr | grep -q "digitalWrite"

echo "[12/27] Testing K001/K002/K004/K005 compiler diagnostics..."
printf "sensor x: Unknown @ gpio(pin: 1)\n" > /tmp/k001.kr
./karac check /tmp/k001.kr 2>&1 | grep -q "K001"
printf "unit Percent\nrule r every 5s {\nif nope < 10%% {\n}\n}\n" > /tmp/k002.kr
./karac check /tmp/k002.kr 2>&1 | grep -q "K002"
printf "unit Percent\nsensor s: Percent @ gpio(pin: 1)\nrule r every 5s {\nif s < 10%% {\nnope.off()\n}\n}\n" > /tmp/k004.kr
./karac check /tmp/k004.kr 2>&1 | grep -q "K004"
printf "unit Percent\nrule r every 5s {\nai_decide Missing min_confidence 0.8\n}\n" > /tmp/k005.kr
./karac check /tmp/k005.kr 2>&1 | grep -q "K005"
rm -f /tmp/k001.kr /tmp/k002.kr /tmp/k004.kr /tmp/k005.kr

echo "[13/27] Testing DHT22 driver in emit-ino (single #include)..."
DHT_OUT=$(./karac emit-ino examples/greenhouse_dht22.kr)
test "$(echo "$DHT_OUT" | grep -c '#include <DHT.h>')" -eq 1

echo "[14/27] Testing karac doctor and --loop 3..."
./karac doctor | grep -q "cc"
test "$(./irigasi 20 0.92 --csv --loop 3 | wc -l | tr -d ' ')" -eq 3

echo "[15/27] Testing karac check --json (valid & K003 error + hint)..."
./karac check --json examples/irigasi_ai.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["rules"]==1'
set +e
./karac check --json examples/bad_unit.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K003" and "hint" in d["diagnostics"][0]'
RC=$?
set -e
test "$RC" -eq 0

echo "[16/27] Testing karac sim --json (including > operator fix)..."
./karac sim --json examples/factory_bme280.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["ticks"][0]["action"]=="blower.on()" and d["ticks"][-1]["failsafe"] is True'

echo "[17/27] Testing karac fmt (--check & --stdout)..."
printf 'unit Percent\nrule r every 5s {\nif s < 10%% {\n}\n}\n' > /tmp/k_fmt.kr
./karac fmt --stdout /tmp/k_fmt.kr | grep -q '^    if s < 10% {$'
set +e
./karac fmt --check /tmp/k_fmt.kr >/dev/null 2>&1
FRC=$?
set -e
test "$FRC" -eq 1
rm -f /tmp/k_fmt.kr

echo "[18/27] Testing BME280 + PWM driver in emit-ino..."
BME_OUT=$(./karac emit-ino examples/factory_bme280.kr)
echo "$BME_OUT" | grep -q "Adafruit_BME280.h"
echo "$BME_OUT" | grep -q "analogWrite"

echo "[19/27] Testing Modbus RS485 driver in emit-ino..."
./karac emit-ino examples/irigasi_ai.kr | grep -q "ModbusMaster.h"

echo "[20/27] Testing llms.txt & SKILL.md exist and remain compact..."
test -f llms.txt && test -f SKILL.md
test "$(wc -l < llms.txt | tr -d ' ')" -le 100
test "$(wc -l < SKILL.md | tr -d ' ')" -le 100

echo "[21/27] Testing compound condition (&&) and block comments..."
./karac check --json examples/greenhouse_compound.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["sensors"]==2'
./karac graph examples/greenhouse_compound.kr | grep -q "S_lembab"
printf 'unit Celsius\nunit Percent\nsensor suhu: Celsius @ gpio(pin: 1)\nsensor lembab: Percent @ gpio(pin: 2)\nactuator k: relay @ gpio(pin: 3)\nrule r every 5s {\n    if suhu > 30C && lembab < 50C {\n        k.on(for: 5s)\n    }\n}\n' > /tmp/k_bad_c2.kr
set +e
./karac check --json /tmp/k_bad_c2.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K003"'
CRC=$?
set -e
test "$CRC" -eq 0
rm -f /tmp/k_bad_c2.kr

echo "[22/27] Testing karac outline (text & --json)..."
./karac outline --json examples/greenhouse_compound.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["rules"][0]["compound"] is True and len(d["sensors"])==2'
./karac outline examples/greenhouse_compound.kr | grep -q "sensor suhu"

echo "[23/27] Testing karac fmt --check on examples/greenhouse_compound.kr..."
./karac fmt --check examples/greenhouse_compound.kr

echo "[24/27] Testing K006 duplicate GPIO pin diagnostic..."
printf 'unit Percent\nsensor s1: Percent @ gpio(pin: 4)\nactuator a1: relay @ gpio(pin: 4)\n' > /tmp/k_dup_pin.kr
set +e
./karac check --json /tmp/k_dup_pin.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K006"'
PRC=$?
set -e
test "$PRC" -eq 0
rm -f /tmp/k_dup_pin.kr

echo "[25/27] Testing emit-ino multi-sensor, parsed addr/reg, timer & isnan failsafe..."
INO_C=$(./karac emit-ino examples/greenhouse_compound.kr)
echo "$INO_C" | grep -q "bme.begin(0x76)"
echo "$INO_C" | grep -q "dht.readHumidity()"
echo "$INO_C" | grep -q "!isnan(val1)"
echo "$INO_C" | grep -q "15000UL"
echo "$INO_C" | grep -q "offAt_kipas"
echo "$INO_C" | grep -q "esp_task_wdt"
echo "$INO_C" | grep -q "Serial.print"

echo "[26/27] Testing emit-ino parses Modbus addr & reg..."
printf 'unit Bar\nsensor p: Bar @ modbus(addr: 2, reg: 0x20)\nactuator v: relay @ gpio(pin: 22)\nrule r every 5s {\n    if p > 8bar {\n        v.on(for: 10s)\n    } else {\n        v.off()\n    }\n} failsafe {\n    v.off()\n}\n' > /tmp/k_mb.kr
MB_INO=$(./karac emit-ino /tmp/k_mb.kr)
echo "$MB_INO" | grep -q "node.begin(2, Serial)"
echo "$MB_INO" | grep -q "readHoldingRegisters(0x20, 1)"
rm -f /tmp/k_mb.kr

echo "[27/27] Testing karac emit-st (IEC 61131-3 PLC Structured Text)..."
ST_OUT=$(./karac emit-st examples/greenhouse_compound.kr)
echo "$ST_OUT" | grep -q "PROGRAM KaraMain"
echo "$ST_OUT" | grep -q "END_VAR"
echo "$ST_OUT" | grep -q "AND"
echo "$ST_OUT" | grep -q "FAILSAFE"
echo "$ST_OUT" | grep -q "END_PROGRAM"

echo "All 27 Kara v0.9.0 smoke tests passed!"
