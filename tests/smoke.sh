#!/bin/sh
set -eu

echo "[1/5] karac --version..."
./karac --version | grep -q "karac 0.1.0"

echo "[2/5] karac check examples/irigasi.kr..."
./karac check examples/irigasi.kr | grep -q "OK:"

echo "[3/5] karac build examples/irigasi.kr -o irigasi..."
./karac build examples/irigasi.kr -o irigasi

echo "[4/5] Testing dry soil (20%) triggers pompa.on..."
./irigasi 20 | grep -q "pompa.on"

echo "[5/5] Testing sensor error triggers FAILSAFE..."
if ./irigasi err | grep -q "FAILSAFE"; then
    echo "FAILSAFE verified!"
else
    exit 1
fi

echo "All Kara smoke tests passed!"
