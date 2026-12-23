#!/bin/sh
set -eu

echo "[1/14] karac --version..."
./karac --version | grep -q "karac 0.5.0"

echo "[2/11] karac check examples/irigasi_ai.kr..."
./karac check examples/irigasi_ai.kr | grep -q "OK:"

echo "[3/11] Testing K003 unit mismatch rejects bad_unit.kr..."
if ./karac check examples/bad_unit.kr 2>&1 | grep -q "K003"; then
    echo "K003 unit mismatch verified!"
else
    exit 1
fi

echo "[4/11] karac build examples/irigasi_ai.kr -o irigasi..."
./karac build examples/irigasi_ai.kr -o irigasi

echo "[5/11] Testing dry soil (20%, conf 0.92) triggers pompa.on..."
./irigasi 20 0.92 | grep -q "pompa.on"

echo "[6/11] Testing low AI confidence (20%, conf 0.60) triggers ALERT..."
./irigasi 20 0.60 | grep -q "ALERT"

echo "[7/11] Testing --json (with zscore) and --csv telemetry..."
./irigasi 20 0.92 --json | grep -q '"zscore":'
./irigasi 20 0.92 --csv | grep -q "irigasi_ai,tanah,20.0,0.92,ok"

echo "[8/11] Testing FAILSAFE on sensor error..."
if ./irigasi err | grep -q "FAILSAFE"; then
    echo "FAILSAFE verified!"
else
    exit 1
fi

echo "[9/11] Testing karac sim (HIL + anomaly Z-score + failsafe)..."
./karac sim examples/irigasi_ai.kr | grep -q "ANOMALY"

echo "[10/11] Testing karac graph (Mermaid topology)..."
./karac graph examples/irigasi_ai.kr | grep -q "flowchart LR"

echo "[11/12] Testing karac emit-ino (Arduino/ESP32 target)..."
./karac emit-ino examples/irigasi_ai.kr | grep -q "digitalWrite"

echo "[12/14] Testing K001/K002/K004/K005 compiler diagnostics..."
printf "sensor x: Unknown @ gpio(pin: 1)\n" > /tmp/k001.kr
./karac check /tmp/k001.kr 2>&1 | grep -q "K001"
printf "unit Percent\nrule r every 5s {\nif nope < 10%% {\n}\n}\n" > /tmp/k002.kr
./karac check /tmp/k002.kr 2>&1 | grep -q "K002"
printf "unit Percent\nsensor s: Percent @ gpio(pin: 1)\nrule r every 5s {\nif s < 10%% {\nnope.off()\n}\n}\n" > /tmp/k004.kr
./karac check /tmp/k004.kr 2>&1 | grep -q "K004"
printf "unit Percent\nrule r every 5s {\nai_decide Missing min_confidence 0.8\n}\n" > /tmp/k005.kr
./karac check /tmp/k005.kr 2>&1 | grep -q "K005"
rm -f /tmp/k001.kr /tmp/k002.kr /tmp/k004.kr /tmp/k005.kr

echo "[13/14] Testing DHT22 driver in emit-ino..."
./karac emit-ino examples/greenhouse_dht22.kr | grep -q "DHT.h"

echo "[14/14] Testing karac doctor and --loop 3..."
./karac doctor | grep -q "cc"
test "$(./irigasi 20 0.92 --csv --loop 3 | wc -l | tr -d ' ')" -eq 3

echo "All 14 Kara v0.5 smoke tests passed!"
