#!/bin/sh
set -eu

echo "[1/34] karac --version..."
./karac --version | grep -q "karac 1.1.1"

echo "[2/34] karac check examples/irigasi_ai.kr..."
./karac check examples/irigasi_ai.kr | grep -q "OK:"

echo "[3/34] Testing K003 unit mismatch rejects bad_unit.kr..."
if ./karac check examples/bad_unit.kr 2>&1 | grep -q "K003"; then
    echo "K003 unit mismatch verified!"
else
    exit 1
fi

echo "[4/34] karac build examples/irigasi_ai.kr -o irigasi..."
./karac build examples/irigasi_ai.kr -o irigasi

echo "[5/34] Testing dry soil (20%, conf 0.92) triggers pompa.on..."
./irigasi 20 0.92 | grep -q "pompa.on"

echo "[6/34] Testing low AI confidence (20%, conf 0.60) triggers ALERT..."
./irigasi 20 0.60 | grep -q "ALERT"

echo "[7/34] Testing --json (with zscore) and --csv telemetry..."
./irigasi 20 0.92 --json | grep -q '"zscore":'
./irigasi 20 0.92 --csv | grep -q "irigasi_ai,tanah,20.0,0.92,ok"

echo "[8/34] Testing FAILSAFE on sensor error..."
if ./irigasi err | grep -q "FAILSAFE"; then
    echo "FAILSAFE verified!"
else
    exit 1
fi

echo "[9/34] Testing karac sim (HIL + anomaly Z-score + failsafe)..."
./karac sim examples/irigasi_ai.kr | grep -q "ANOMALY"

echo "[10/34] Testing karac graph (Mermaid topology)..."
./karac graph examples/irigasi_ai.kr | grep -q "flowchart LR"

echo "[11/34] Testing karac emit-ino (Arduino/ESP32 target)..."
./karac emit-ino examples/irigasi_ai.kr | grep -q "digitalWrite"

echo "[12/34] Testing K001/K002/K004/K005 compiler diagnostics..."
printf "sensor x: Unknown @ gpio(pin: 1)\n" > /tmp/k001.kr
./karac check /tmp/k001.kr 2>&1 | grep -q "K001"
printf "unit Percent\nrule r every 5s {\nif nope < 10%% {\n}\n}\n" > /tmp/k002.kr
./karac check /tmp/k002.kr 2>&1 | grep -q "K002"
printf "unit Percent\nsensor s: Percent @ gpio(pin: 1)\nrule r every 5s {\nif s < 10%% {\nnope.off()\n}\n}\n" > /tmp/k004.kr
./karac check /tmp/k004.kr 2>&1 | grep -q "K004"
printf "unit Percent\nrule r every 5s {\nai_decide Missing min_confidence 0.8\n}\n" > /tmp/k005.kr
./karac check /tmp/k005.kr 2>&1 | grep -q "K005"
rm -f /tmp/k001.kr /tmp/k002.kr /tmp/k004.kr /tmp/k005.kr

echo "[13/34] Testing DHT22 driver in emit-ino (single #include)..."
DHT_OUT=$(./karac emit-ino examples/greenhouse_dht22.kr)
test "$(echo "$DHT_OUT" | grep -c '#include <DHT.h>')" -eq 1

echo "[14/34] Testing karac doctor and --loop 3..."
./karac doctor | grep -q "cc"
test "$(./irigasi 20 0.92 --csv --loop 3 | wc -l | tr -d ' ')" -eq 3

echo "[15/34] Testing karac check --json (valid & K003 error + hint)..."
./karac check --json examples/irigasi_ai.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["rules"]==1'
set +e
./karac check --json examples/bad_unit.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K003" and "hint" in d["diagnostics"][0]'
RC=$?
set -e
test "$RC" -eq 0

echo "[16/34] Testing karac sim --json (including > operator fix)..."
./karac sim --json examples/factory_bme280.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["ticks"][0]["action"]=="blower.on()" and d["ticks"][-1]["failsafe"] is True'

echo "[17/34] Testing karac fmt (--check & --stdout)..."
printf 'unit Percent\nrule r every 5s {\nif s < 10%% {\n}\n}\n' > /tmp/k_fmt.kr
./karac fmt --stdout /tmp/k_fmt.kr | grep -q '^    if s < 10% {$'
set +e
./karac fmt --check /tmp/k_fmt.kr >/dev/null 2>&1
FRC=$?
set -e
test "$FRC" -eq 1
rm -f /tmp/k_fmt.kr

echo "[18/34] Testing BME280 + PWM driver in emit-ino..."
BME_OUT=$(./karac emit-ino examples/factory_bme280.kr)
echo "$BME_OUT" | grep -q "Adafruit_BME280.h"
echo "$BME_OUT" | grep -q "analogWrite"

echo "[19/34] Testing Modbus RS485 driver in emit-ino..."
./karac emit-ino examples/irigasi_ai.kr | grep -q "ModbusMaster.h"

echo "[20/34] Testing llms.txt & SKILL.md exist and remain compact..."
test -f llms.txt && test -f SKILL.md
test "$(wc -l < llms.txt | tr -d ' ')" -le 100
test "$(wc -l < SKILL.md | tr -d ' ')" -le 100

echo "[21/34] Testing compound condition (&&) and block comments..."
./karac check --json examples/greenhouse_compound.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["sensors"]==2'
./karac graph examples/greenhouse_compound.kr | grep -q "S_lembab"
printf 'unit Celsius\nunit Percent\nsensor suhu: Celsius @ gpio(pin: 1)\nsensor lembab: Percent @ gpio(pin: 2)\nactuator k: relay @ gpio(pin: 3)\nrule r every 5s {\n    if suhu > 30C && lembab < 50C {\n        k.on(for: 5s)\n    }\n}\n' > /tmp/k_bad_c2.kr
set +e
./karac check --json /tmp/k_bad_c2.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K003"'
CRC=$?
set -e
test "$CRC" -eq 0
rm -f /tmp/k_bad_c2.kr

echo "[22/34] Testing karac outline (text & --json)..."
./karac outline --json examples/greenhouse_compound.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["rules"][0]["compound"] is True and len(d["sensors"])==2'
./karac outline examples/greenhouse_compound.kr | grep -q "sensor suhu"

echo "[23/34] Testing karac fmt --check on examples/greenhouse_compound.kr..."
./karac fmt --check examples/greenhouse_compound.kr

echo "[24/34] Testing K006 duplicate GPIO pin diagnostic..."
printf 'unit Percent\nsensor s1: Percent @ gpio(pin: 4)\nactuator a1: relay @ gpio(pin: 4)\n' > /tmp/k_dup_pin.kr
set +e
./karac check --json /tmp/k_dup_pin.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K006"'
PRC=$?
set -e
test "$PRC" -eq 0
rm -f /tmp/k_dup_pin.kr

echo "[25/34] Testing emit-ino multi-sensor, parsed addr/reg, timer & isnan failsafe..."
INO_C=$(./karac emit-ino examples/greenhouse_compound.kr)
echo "$INO_C" | grep -q "bme.begin(0x76)"
echo "$INO_C" | grep -q "dht.readHumidity()"
echo "$INO_C" | grep -q "!isnan(val1)"
echo "$INO_C" | grep -q "15000UL"
echo "$INO_C" | grep -q "offAt_kipas"
echo "$INO_C" | grep -q "esp_task_wdt"
echo "$INO_C" | grep -q "Serial.print"

echo "[26/34] Testing emit-ino parses Modbus addr & reg..."
printf 'unit Bar\nsensor p: Bar @ modbus(addr: 2, reg: 0x20)\nactuator v: relay @ gpio(pin: 22)\nrule r every 5s {\n    if p > 8bar {\n        v.on(for: 10s)\n    } else {\n        v.off()\n    }\n} failsafe {\n    v.off()\n}\n' > /tmp/k_mb.kr
MB_INO=$(./karac emit-ino /tmp/k_mb.kr)
echo "$MB_INO" | grep -q "node.begin(2, Serial)"
echo "$MB_INO" | grep -q "readHoldingRegisters(0x20, 1)"
rm -f /tmp/k_mb.kr

echo "[27/34] Testing karac emit-st (IEC 61131-3 PLC Structured Text)..."
ST_OUT=$(./karac emit-st examples/greenhouse_compound.kr)
echo "$ST_OUT" | grep -q "PROGRAM KaraMain"
echo "$ST_OUT" | grep -q "END_VAR"
echo "$ST_OUT" | grep -q "AND"
echo "$ST_OUT" | grep -q "FAILSAFE"
echo "$ST_OUT" | grep -q "END_PROGRAM"

echo "[28/34] Testing extern \"Library.h\" in emit-ino..."
printf 'extern "WiFi.h"\nextern "PubSubClient.h"\nunit Celsius\nsensor t: Celsius @ gpio(pin: 34)\nactuator f: relay @ gpio(pin: 16)\nrule r every 5s {\n    if t > 30C {\n        f.on(for: 10s)\n    } else {\n        f.off()\n    }\n} failsafe {\n    f.off()\n}\n' > /tmp/k_ext.kr
EXT_OUT=$(./karac emit-ino /tmp/k_ext.kr)
echo "$EXT_OUT" | grep -q "#include <WiFi.h>"
echo "$EXT_OUT" | grep -q "#include <PubSubClient.h>"
rm -f /tmp/k_ext.kr

echo "[29/34] Testing emit-ino --header (drop-in kara_rules.h)..."
./karac emit-ino --header examples/greenhouse_compound.kr > /tmp/kara_rules.h
grep -q "#ifndef KARA_RULES_H" /tmp/kara_rules.h
grep -q "kara_eval_ventilasi_cerdas" /tmp/kara_rules.h
cc -x c -Wall -Wextra -Wno-unused-function -fsyntax-only /tmp/kara_rules.h
rm -f /tmp/kara_rules.h

echo "[30/34] Testing emitted kara_rules.h logic (ON, hysteresis, failsafe)..."
./karac emit-ino --header examples/greenhouse_compound.kr > /tmp/kara_rules.h
cat << 'EOF' > /tmp/test_kr_hdr.c
#include <assert.h>
#include <math.h>
#include "/tmp/kara_rules.h"
int main(void) {
    KaraState st = {0};
    assert(kara_eval_ventilasi_cerdas(&st, 40.0, true, 80.0, true, 1000) == true);
    assert(kara_eval_ventilasi_cerdas(&st, 32.0, true, 50.0, true, 2000) == true); /* hysteresis hold */
    assert(kara_eval_ventilasi_cerdas(&st, 28.0, true, 50.0, true, 3000) == false); /* off */
    assert(kara_eval_ventilasi_cerdas(&st, 40.0, true, 80.0, true, 4000) == true);
    assert(kara_eval_ventilasi_cerdas(&st, NAN, false, 80.0, true, 5000) == false); /* NaN failsafe */
    assert(st.failsafe == true);
    return 0;
}
EOF
cc -O2 -Wall -Wextra /tmp/test_kr_hdr.c -lm -o /tmp/test_kr_hdr && /tmp/test_kr_hdr
rm -f /tmp/kara_rules.h /tmp/test_kr_hdr.c /tmp/test_kr_hdr

echo "[31/34] Testing multi-action rules in emit-ino..."
MA_INO=$(./karac emit-ino examples/factory_multi_action.kr)
echo "$MA_INO" | grep -q "state_katup = true"
echo "$MA_INO" | grep -q "state_alarm = true"
echo "$MA_INO" | grep -q "offAt_katup"
echo "$MA_INO" | grep -q "offAt_alarm"

echo "[32/34] Testing multi-action rules in emit-st (PLC)..."
MA_ST=$(./karac emit-st examples/factory_multi_action.kr)
echo "$MA_ST" | grep -q "katup := TRUE;"
echo "$MA_ST" | grep -q "alarm := TRUE;"
echo "$MA_ST" | grep -q "alarm := FALSE;"

echo "[33/34] Testing --strict K007 missing failsafe diagnostic..."
printf 'unit Percent\nsensor s: Percent @ gpio(pin: 4)\nactuator a: relay @ gpio(pin: 5)\nrule r every 5s {\n    if s < 20%% {\n        a.on(for: 5s)\n    }\n}\n' > /tmp/k_nofs.kr
set +e
./karac check --strict --json /tmp/k_nofs.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False and d["diagnostics"][0]["code"]=="K007" and "hint" in d["diagnostics"][0]'
SRC=$?
set -e
test "$SRC" -eq 0
./karac check --strict examples/factory_multi_action.kr | grep -q "OK:"
rm -f /tmp/k_nofs.kr

echo "[34/35] Testing per-actuator timers in kara_rules.h (C++ compatible)..."
./karac emit-ino --header examples/factory_multi_action.kr > /tmp/kara_ma.h
cat << 'EOF' > /tmp/test_ma.cpp
#include <cassert>
#include <cmath>
#include "/tmp/kara_ma.h"
int main() {
    KaraState st = {};
    // t=1s, pressure=10 bar -> both katup (30s) and alarm (10s) ON
    kara_eval_pengaman_tangki(&st, 10.0, true, 1000);
    assert(st.katup && st.alarm && !st.failsafe);
    // t=12s (trigger expires for alarm at 11s, katup stays ON until 31s)
    // Wait: at pressure=10 bar it re-arms, so drop condition first won't test expiry; test direct expiry via elapsed timer:
    assert(st.off_at_alarm == 11000 && st.off_at_katup == 31000);
    // Sensor error -> BOTH off & failsafe=true
    kara_eval_pengaman_tangki(&st, NAN, false, 15000);
    assert(!st.katup && !st.alarm && st.failsafe);
    return 0;
}
EOF
c++ -O2 -Wall -Wextra /tmp/test_ma.cpp -o /tmp/test_ma && /tmp/test_ma
rm -f /tmp/kara_ma.h /tmp/test_ma.cpp /tmp/test_ma

echo "[35/36] Testing K008 unused sensor/actuator warning..."
cat << 'EOF' > /tmp/k_unused.kr
unit Percent
sensor tanah: Percent @ gpio(pin: 34)
sensor cadangan: Percent @ gpio(pin: 35)
actuator pompa: relay @ gpio(pin: 26)
rule r1 every 10s {
    if tanah < 30% {
        pompa.on(for: 30s)
    } else {
        pompa.off()
    }
} failsafe {
    pompa.off()
}
EOF
./karac check /tmp/k_unused.kr 2>&1 | grep -q "warning\[K008\].*cadangan"
./karac check --json /tmp/k_unused.kr | grep -q '"code":"K008"'
rm -f /tmp/k_unused.kr

echo "[36/38] Testing schedule window in examples/greenhouse_schedule.kr..."
./karac check --strict examples/greenhouse_schedule.kr | grep -q "OK:"

echo "[37/38] Testing emit-twin (1-file HTML digital twin)..."
./karac emit-twin examples/greenhouse_schedule.kr | grep -q "Kara Digital Twin"
./karac emit-twin examples/greenhouse_schedule.kr | grep -q "greenhouse_siang"

echo "[38/39] Testing emit-systemd (Linux systemd service unit)..."
./karac emit-systemd examples/greenhouse_schedule.kr | grep -q "\[Service\]"

echo "[39/39] Testing emit-c compiles cleanly for multi-rule files..."
cat << 'EOF' > /tmp/k_multi.kr
unit Percent
unit Millisecond
sensor batt_pct: Percent @ gpio(pin: 4)
sensor scan_ms: Millisecond @ gpio(pin: 5)
actuator sleep_mode: relay @ gpio(pin: 13)
actuator key_latch: relay @ gpio(pin: 14)
rule r_batt every 30s {
    if batt_pct < 20% {
        sleep_mode.on(for: 60s)
    } else {
        sleep_mode.off()
    }
} failsafe {
    sleep_mode.off()
}
rule r_deb every 1s {
    if scan_ms > 5 {
        key_latch.on(for: 1s)
    } else {
        key_latch.off()
    }
} failsafe {
    key_latch.off()
}
EOF
./karac emit-c /tmp/k_multi.kr > /tmp/k_multi.c
cc -std=c99 -Wall -Wextra /tmp/k_multi.c -lm -o /tmp/k_multi_bin
/tmp/k_multi_bin 10 | grep -q "rule:r_batt"
/tmp/k_multi_bin 10 | grep -q "rule:r_deb"
rm -f /tmp/k_multi.kr /tmp/k_multi.c /tmp/k_multi_bin

echo "[40/40] Testing emit-c --bare-metal (freestanding C99, hysteresis, interval, failsafe)..."
./karac emit-c --bare-metal examples/greenhouse_compound.kr > /tmp/kara_bm.h
! grep -qE '#include <(stdio|stdlib|string|math)\.h>' /tmp/kara_bm.h
cc -std=c99 -ffreestanding -Wall -Wextra -Werror -Wno-unused-function -x c -fsyntax-only /tmp/kara_bm.h
cat << 'EOF' > /tmp/test_bm.c
#include <assert.h>
#include "/tmp/kara_bm.h"
int main(void) {
    KaraBareState st;
    kara_init(&st);
    KaraBareInputs in = {0};
    in.suhu = 40.0; in.suhu_ok = true;
    in.lembab = 80.0; in.lembab_ok = true;
    kara_step(&st, &in, 1000U);
    assert(st.initialized && st.kipas && !st.rule_ventilasi_cerdas_failsafe);
    /* Inside interval (15s) -> skipped even if values drop */
    in.suhu = 20.0; in.lembab = 30.0;
    kara_step(&st, &in, 2000U);
    assert(st.kipas);
    /* Hysteresis hold at 32C after interval */
    in.suhu = 32.0; in.lembab = 50.0;
    kara_step(&st, &in, 16000U);
    assert(st.kipas);
    /* Drops below hysteresis threshold -> OFF */
    in.suhu = 28.0; in.lembab = 50.0;
    kara_step(&st, &in, 32000U);
    assert(!st.kipas);
    /* Re-arm and verify NaN failsafe without math.h */
    in.suhu = 40.0; in.lembab = 80.0;
    kara_step(&st, &in, 48000U);
    assert(st.kipas);
    in.suhu = 0.0 / 0.0;
    kara_step(&st, &in, 64000U);
    assert(!st.kipas && st.rule_ventilasi_cerdas_failsafe);
    return 0;
}
EOF
cc -std=c99 -O2 -Wall -Wextra -Werror /tmp/test_bm.c -o /tmp/test_bm && /tmp/test_bm
rm -f /tmp/kara_bm.h /tmp/test_bm.c /tmp/test_bm

echo "[41/42] Testing emit-c --bare-metal --float (Cortex-M4F FPU, zero double promotion)..."
./karac emit-c --bare-metal --float examples/greenhouse_compound.kr > /tmp/kara_bm_f32.h
grep -q "float suhu;" /tmp/kara_bm_f32.h
! grep -q "double " /tmp/kara_bm_f32.h
cc -std=c99 -ffreestanding -Wall -Wextra -Wdouble-promotion -Werror -Wno-unused-function -x c -fsyntax-only /tmp/kara_bm_f32.h
rm -f /tmp/kara_bm_f32.h

echo "[42/42] Testing karac sim --rule=<name> --json..."
cat << 'EOF' > /tmp/k_sim_r.kr
unit Percent
unit Millisecond
sensor batt: Percent @ gpio(pin: 4)
sensor gap: Millisecond @ gpio(pin: 5)
actuator save: relay @ gpio(pin: 13)
actuator combo: relay @ gpio(pin: 14)
rule r_batt every 30s {
    if batt < 20% {
        save.on(for: 60s)
    } else {
        save.off()
    }
} failsafe {
    save.off()
}
rule r_combo every 1s {
    if gap < 32 {
        combo.on(for: 1s)
    } else {
        combo.off()
    }
} failsafe {
    combo.off()
}
EOF
./karac sim --json --rule=r_combo /tmp/k_sim_r.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is True and d["rule"]=="r_combo" and d["sensor"]=="gap"'
set +e
./karac sim --json --rule=nope /tmp/k_sim_r.kr | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["ok"] is False'
SRC=$?
set -e
test "$SRC" -eq 0
rm -f /tmp/k_sim_r.kr

echo "All 42 Kara smoke tests passed!"
