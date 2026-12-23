#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ITEMS 64
#define MAX_NAME 64

typedef struct {
    char name[MAX_NAME];
} Unit;

typedef struct {
    char name[MAX_NAME];
    char unit[MAX_NAME];
    char spec[128];
    int pin;
} Sensor;

typedef struct {
    char name[MAX_NAME];
    char kind[MAX_NAME];
    char spec[128];
    int pin;
} Actuator;

typedef struct {
    char name[MAX_NAME];
} Schema;

typedef struct {
    char name[MAX_NAME];
    char interval[MAX_NAME];
    char sensor_name[MAX_NAME];
    char op[4];
    double threshold;
    char threshold_unit[MAX_NAME];
    bool has_hysteresis;
    double off_threshold;
    bool has_ai_gate;
    double min_confidence;
    char schema_name[MAX_NAME];
    char on_actuator[MAX_NAME];
    char off_actuator[MAX_NAME];
    char failsafe_actuator[MAX_NAME];
    int duration_s;
    bool has_failsafe;
} Rule;

typedef struct {
    Unit units[MAX_ITEMS];
    int unit_count;
    Sensor sensors[MAX_ITEMS];
    int sensor_count;
    Actuator actuators[MAX_ITEMS];
    int actuator_count;
    Schema schemas[MAX_ITEMS];
    int schema_count;
    Rule rules[MAX_ITEMS];
    int rule_count;
} Program;

static bool has_unit(const Program *p, const char *name) {
    for (int i = 0; i < p->unit_count; i++) {
        if (strcmp(p->units[i].name, name) == 0) return true;
    }
    return false;
}

static const Sensor *find_sensor(const Program *p, const char *name) {
    for (int i = 0; i < p->sensor_count; i++) {
        if (strcmp(p->sensors[i].name, name) == 0) return &p->sensors[i];
    }
    return NULL;
}

static const Actuator *find_actuator(const Program *p, const char *name) {
    for (int i = 0; i < p->actuator_count; i++) {
        if (strcmp(p->actuators[i].name, name) == 0) return &p->actuators[i];
    }
    return NULL;
}

static bool has_schema(const Program *p, const char *name) {
    for (int i = 0; i < p->schema_count; i++) {
        if (strcmp(p->schemas[i].name, name) == 0) return true;
    }
    return false;
}

static int parse_pin(const char *spec, int fallback) {
    const char *p = strstr(spec, "pin:");
    if (!p) return fallback;
    return atoi(p + 4);
}

static const char *suffix_to_unit(const char *suffix, const char *fallback) {
    if (!suffix || suffix[0] == '\0') return fallback;
    if (strcmp(suffix, "%") == 0) return "Percent";
    if (strcmp(suffix, "C") == 0) return "Celsius";
    if (strcmp(suffix, "F") == 0) return "Fahrenheit";
    if (strcmp(suffix, "bar") == 0) return "Bar";
    if (strcmp(suffix, "psi") == 0) return "psi";
    if (strcmp(suffix, "L") == 0) return "Liter";
    if (strcmp(suffix, "mL") == 0) return "mL";
    if (strcmp(suffix, "W") == 0) return "Watt";
    if (strcmp(suffix, "pH") == 0) return "pH";
    if (strcmp(suffix, "V") == 0) return "Volt";
    if (strcmp(suffix, "RPM") == 0) return "RPM";
    if (strcmp(suffix, "s") == 0) return "Second";
    return suffix;
}

static void trim(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || isspace((unsigned char)s[len - 1])))
        s[--len] = '\0';
    char *start = s;
    while (*start && isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);
}

static int parse_file(const char *path, Program *p) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "error: cannot open '%s'\n", path);
        return 1;
    }

    char line[512];
    int line_no = 0;
    Rule *cur_rule = NULL;
    bool in_failsafe = false;

    while (fgets(line, sizeof(line), f)) {
        line_no++;
        trim(line);
        if (line[0] == '\0' || (line[0] == '/' && line[1] == '/')) continue;

        if (strncmp(line, "unit ", 5) == 0) {
            char name[MAX_NAME];
            if (sscanf(line + 5, "%63s", name) == 1 && p->unit_count < MAX_ITEMS) {
                strncpy(p->units[p->unit_count++].name, name, MAX_NAME - 1);
            }
        } else if (strncmp(line, "schema ", 7) == 0) {
            char name[MAX_NAME];
            if (sscanf(line + 7, "%63s", name) == 1 && p->schema_count < MAX_ITEMS) {
                strncpy(p->schemas[p->schema_count++].name, name, MAX_NAME - 1);
            }
        } else if (strncmp(line, "sensor ", 7) == 0) {
            char name[MAX_NAME], unit[MAX_NAME], spec[128] = {0};
            if (sscanf(line + 7, "%63[^:]: %63s @ %127[^\n]", name, unit, spec) >= 2) {
                trim(name);
                trim(unit);
                trim(spec);
                if (!has_unit(p, unit)) {
                    fprintf(stderr, "error[K001] %s:%d: undeclared unit '%s' for sensor '%s'\n",
                            path, line_no, unit, name);
                    fclose(f);
                    return 1;
                }
                if (p->sensor_count < MAX_ITEMS) {
                    Sensor *s = &p->sensors[p->sensor_count++];
                    strncpy(s->name, name, MAX_NAME - 1);
                    strncpy(s->unit, unit, MAX_NAME - 1);
                    strncpy(s->spec, spec, sizeof(s->spec) - 1);
                    s->pin = parse_pin(spec, 34);
                }
            }
        } else if (strncmp(line, "actuator ", 9) == 0) {
            char name[MAX_NAME], kind[MAX_NAME], spec[128] = {0};
            if (sscanf(line + 9, "%63[^:]: %63s @ %127[^\n]", name, kind, spec) >= 2) {
                trim(name);
                trim(kind);
                trim(spec);
                if (p->actuator_count < MAX_ITEMS) {
                    Actuator *a = &p->actuators[p->actuator_count++];
                    strncpy(a->name, name, MAX_NAME - 1);
                    strncpy(a->kind, kind, MAX_NAME - 1);
                    strncpy(a->spec, spec, sizeof(a->spec) - 1);
                    a->pin = parse_pin(spec, 18);
                }
            }
        } else if (strncmp(line, "rule ", 5) == 0) {
            char name[MAX_NAME], interval[MAX_NAME];
            if (sscanf(line + 5, "%63s every %63s", name, interval) == 2 && p->rule_count < MAX_ITEMS) {
                cur_rule = &p->rules[p->rule_count++];
                memset(cur_rule, 0, sizeof(*cur_rule));
                strncpy(cur_rule->name, name, MAX_NAME - 1);
                strncpy(cur_rule->interval, interval, MAX_NAME - 1);
                in_failsafe = false;
            }
        } else if (cur_rule && strncmp(line, "hysteresis ", 11) == 0) {
            cur_rule->has_hysteresis = true;
            cur_rule->off_threshold = atof(line + 11);
        } else if (cur_rule && strncmp(line, "ai_decide ", 10) == 0) {
            char sname[MAX_NAME];
            double min_c = 0.80;
            if (sscanf(line + 10, "%63s min_confidence %lf", sname, &min_c) >= 1) {
                if (!has_schema(p, sname)) {
                    fprintf(stderr, "error[K005] %s:%d: undeclared schema '%s'\n", path, line_no, sname);
                    fclose(f);
                    return 1;
                }
                cur_rule->has_ai_gate = true;
                strncpy(cur_rule->schema_name, sname, MAX_NAME - 1);
                cur_rule->min_confidence = min_c;
            }
        } else if (cur_rule && strstr(line, "failsafe")) {
            cur_rule->has_failsafe = true;
            in_failsafe = true;
        } else if (cur_rule && strncmp(line, "if ", 3) == 0) {
            char sname[MAX_NAME], op[4], val_str[32];
            if (sscanf(line + 3, "%63s %3s %31s", sname, op, val_str) == 3) {
                const Sensor *s = find_sensor(p, sname);
                if (!s) {
                    fprintf(stderr, "error[K002] %s:%d: unknown sensor '%s'\n", path, line_no, sname);
                    fclose(f);
                    return 1;
                }
                strncpy(cur_rule->sensor_name, sname, MAX_NAME - 1);
                strncpy(cur_rule->op, op, sizeof(cur_rule->op) - 1);
                char *endp = NULL;
                cur_rule->threshold = strtod(val_str, &endp);
                const char *u = suffix_to_unit(endp, s->unit);
                strncpy(cur_rule->threshold_unit, u, MAX_NAME - 1);
                if (strcmp(cur_rule->threshold_unit, s->unit) != 0) {
                    fprintf(stderr, "error[K003] %s:%d: unit mismatch for sensor '%s' (expected %s, got %s)\n",
                            path, line_no, sname, s->unit, cur_rule->threshold_unit);
                    fclose(f);
                    return 1;
                }
            }
        } else if (cur_rule && strstr(line, ".on(")) {
            char aname[MAX_NAME];
            int dur = 0;
            if (sscanf(line, "%63[^.].on(for: %ds)", aname, &dur) >= 1) {
                trim(aname);
                if (!find_actuator(p, aname)) {
                    fprintf(stderr, "error[K004] %s:%d: unknown actuator '%s'\n", path, line_no, aname);
                    fclose(f);
                    return 1;
                }
                strncpy(cur_rule->on_actuator, aname, MAX_NAME - 1);
                cur_rule->duration_s = dur;
            }
        } else if (cur_rule && strstr(line, ".off()")) {
            char aname[MAX_NAME];
            if (sscanf(line, "%63[^.].off()", aname) == 1) {
                trim(aname);
                if (!find_actuator(p, aname)) {
                    fprintf(stderr, "error[K004] %s:%d: unknown actuator '%s'\n", path, line_no, aname);
                    fclose(f);
                    return 1;
                }
                if (in_failsafe) {
                    strncpy(cur_rule->failsafe_actuator, aname, MAX_NAME - 1);
                } else {
                    strncpy(cur_rule->off_actuator, aname, MAX_NAME - 1);
                }
            }
        }
    }

    fclose(f);
    return 0;
}

static void emit_c(const Program *p, FILE *out) {
    fprintf(out, "/* Generated by karac v0.3 (Kara -> C99) */\n");
    fprintf(out, "#include <stdio.h>\n#include <stdbool.h>\n#include <stdlib.h>\n#include <string.h>\n#include <math.h>\n\n");
    fprintf(out, "/* Offline Blackbox Ring-Buffer (fixed 8 slots) */\n");
    fprintf(out, "static double g_ring[8];\nstatic int g_ring_idx = 0, g_ring_len = 0;\n");
    fprintf(out, "static void ring_push(double v) { g_ring[g_ring_idx] = v; g_ring_idx = (g_ring_idx + 1) %% 8; if (g_ring_len < 8) g_ring_len++; }\n");
    fprintf(out, "static double anomaly_zscore(double v) {\n");
    fprintf(out, "    if (g_ring_len < 3) return 0.0;\n");
    fprintf(out, "    double sum = 0.0; for (int i = 0; i < g_ring_len; i++) sum += g_ring[i];\n");
    fprintf(out, "    double mean = sum / g_ring_len;\n");
    fprintf(out, "    double var = 0.0; for (int i = 0; i < g_ring_len; i++) { double d = g_ring[i] - mean; var += d * d; }\n");
    fprintf(out, "    double sd = sqrt(var / g_ring_len);\n");
    fprintf(out, "    return sd > 1e-6 ? fabs(v - mean) / sd : 0.0;\n");
    fprintf(out, "}\n\n");

    fprintf(out, "int main(int argc, char **argv) {\n");
    fprintf(out, "    double mock_val = 28.0;\n");
    fprintf(out, "    double confidence = 0.92;\n");
    fprintf(out, "    bool sensor_ok = true, json_mode = false, csv_mode = false;\n");
    fprintf(out, "    int pos = 0, loop_count = 1;\n");
    fprintf(out, "    for (int i = 1; i < argc; i++) {\n");
    fprintf(out, "        if (strcmp(argv[i], \"--json\") == 0) json_mode = true;\n");
    fprintf(out, "        else if (strcmp(argv[i], \"--csv\") == 0) csv_mode = true;\n");
    fprintf(out, "        else if (strcmp(argv[i], \"--loop\") == 0 && i + 1 < argc) loop_count = atoi(argv[++i]);\n");
    fprintf(out, "        else if (argv[i][0] == 'e' || argv[i][0] == 'E') sensor_ok = false;\n");
    fprintf(out, "        else if (pos == 0) { mock_val = atof(argv[i]); pos++; }\n");
    fprintf(out, "        else if (pos == 1) { confidence = atof(argv[i]); pos++; }\n");
    fprintf(out, "    }\n");
    fprintf(out, "    for (int tick = 0; tick < loop_count; tick++) {\n");
    fprintf(out, "    ring_push(mock_val);\n\n");

    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        const char *fs_act = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
        fprintf(out, "    const char *action = \"noop\";\n");
        fprintf(out, "    double z = anomaly_zscore(mock_val);\n");
        fprintf(out, "    if (!sensor_ok) {\n");
        fprintf(out, "        action = \"%s.off(failsafe)\";\n", fs_act);
        fprintf(out, "        if (json_mode) printf(\"{\\\"rule\\\":\\\"%s\\\",\\\"sensor\\\":\\\"%s\\\",\\\"status\\\":\\\"failsafe\\\",\\\"action\\\":\\\"%%s\\\"}\\n\", action);\n", r->name, r->sensor_name);
        fprintf(out, "        else if (csv_mode) printf(\"%s,%s,ERR,%%.2f,failsafe,%%s\\n\", confidence, action);\n", r->name, r->sensor_name);
        fprintf(out, "        else printf(\"[rule:%s every %s]\\n  FAILSAFE -> %s.off() (sensor error)\\n\");\n", r->name, r->interval, fs_act);
        fprintf(out, "        return 1;\n    }\n");

        if (r->has_ai_gate) {
            fprintf(out, "    if (confidence < %.2f) {\n", r->min_confidence);
            fprintf(out, "        action = \"alert(low_confidence)\";\n");
            fprintf(out, "        if (json_mode) printf(\"{\\\"rule\\\":\\\"%s\\\",\\\"sensor\\\":\\\"%s\\\",\\\"value\\\":%%.1f,\\\"confidence\\\":%%.2f,\\\"status\\\":\\\"alert\\\",\\\"action\\\":\\\"%%s\\\"}\\n\", mock_val, confidence, action);\n", r->name, r->sensor_name);
            fprintf(out, "        else if (csv_mode) printf(\"%s,%s,%%.1f,%%.2f,alert,%%s\\n\", mock_val, confidence, action);\n", r->name, r->sensor_name);
            fprintf(out, "        else printf(\"[rule:%s every %s]\\n  AI GATE  -> %s confidence %%.2f < %.2f -> ALERT (manual check)\\n\", confidence);\n", r->name, r->interval, r->schema_name, r->min_confidence);
            fprintf(out, "        return 0;\n    }\n");
        }

        fprintf(out, "    if (mock_val %s %.2f) action = \"%s.on(for:%ds)\";\n", r->op, r->threshold, r->on_actuator, r->duration_s);
        fprintf(out, "    else action = \"%s.off()\";\n", r->off_actuator);
        fprintf(out, "    if (json_mode) printf(\"{\\\"rule\\\":\\\"%s\\\",\\\"sensor\\\":\\\"%s\\\",\\\"value\\\":%%.1f,\\\"unit\\\":\\\"%s\\\",\\\"confidence\\\":%%.2f,\\\"zscore\\\":%%.2f,\\\"status\\\":\\\"ok\\\",\\\"action\\\":\\\"%%s\\\"}\\n\", mock_val, confidence, z, action);\n", r->name, r->sensor_name, r->threshold_unit);
        fprintf(out, "    else if (csv_mode) printf(\"%s,%s,%%.1f,%%.2f,ok,%%s\\n\", mock_val, confidence, action);\n", r->name, r->sensor_name);
        fprintf(out, "    else {\n");
        fprintf(out, "        printf(\"[rule:%s every %s]\\n\", \"%s\", \"%s\");\n", "%s", "%s", r->name, r->interval);
        fprintf(out, "        printf(\"  sensor %s = %%.1f %s (z=%%.2f)\\n\", mock_val, z);\n", r->sensor_name, r->threshold_unit);
        fprintf(out, "        printf(\"  ACTION   -> %%s\\n\", action);\n");
        fprintf(out, "    }\n");
    }

    fprintf(out, "    }\n    return 0;\n}\n");
}

static void emit_ino(const Program *p, FILE *out) {
    fprintf(out, "// Generated by karac v0.3 (Kara -> Arduino/ESP32)\n");
    if (p->sensor_count > 0 && strstr(p->sensors[0].spec, "dht22")) {
        fprintf(out, "#include <DHT.h>\n#define DHT_PIN %d\nDHT dht(DHT_PIN, DHT22);\n", p->sensors[0].pin);
    }
    for (int i = 0; i < p->actuator_count; i++) {
        fprintf(out, "const int PIN_%s = %d;\n", p->actuators[i].name, p->actuators[i].pin);
    }
    fprintf(out, "unsigned long lastTick = 0;\n");
    fprintf(out, "bool relayState = false;\n\n");
    fprintf(out, "void setup() {\n  Serial.begin(115200);\n");
    if (p->sensor_count > 0 && strstr(p->sensors[0].spec, "dht22")) {
        fprintf(out, "  dht.begin();\n");
    }
    if (p->sensor_count > 0 && strstr(p->sensors[0].spec, "dht22")) {
        fprintf(out, "#include <DHT.h>\n#define DHT_PIN %d\nDHT dht(DHT_PIN, DHT22);\n", p->sensors[0].pin);
    }
    for (int i = 0; i < p->actuator_count; i++) {
        fprintf(out, "  pinMode(PIN_%s, OUTPUT);\n  digitalWrite(PIN_%s, LOW);\n",
                p->actuators[i].name, p->actuators[i].name);
    }
    fprintf(out, "}\n\nvoid loop() {\n");
    fprintf(out, "  if (millis() - lastTick < 1000) return;\n  lastTick = millis();\n");
    if (p->rule_count > 0) {
        const Rule *r = &p->rules[0];
        if (p->sensor_count > 0 && strstr(p->sensors[0].spec, "dht22")) {
            fprintf(out, "  float val = dht.readTemperature(); // sensor: %s (%s)\n", r->sensor_name, r->threshold_unit);
        } else {
            fprintf(out, "  int raw = analogRead(%d); // sensor: %s (%s)\n",
                    p->sensor_count > 0 ? p->sensors[0].pin : 34, r->sensor_name, r->threshold_unit);
            fprintf(out, "  float val = (raw / 4095.0) * 100.0;\n");
        }
        fprintf(out, "  if (val %s %.2f) relayState = true;\n", r->op, r->threshold);
        if (r->has_hysteresis) {
            fprintf(out, "  else if (val >= %.2f) relayState = false; // hysteresis anti-chatter\n", r->off_threshold);
        } else {
            fprintf(out, "  else relayState = false;\n");
        }
        fprintf(out, "  digitalWrite(PIN_%s, relayState ? HIGH : LOW);\n", r->on_actuator);
    }
    fprintf(out, "}\n");
}

static void emit_graph(const Program *p, FILE *out) {
    fprintf(out, "flowchart LR\n");
    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        fprintf(out, "    S_%s[\"Sensor: %s (%s)\"] --> R_%s{\"Rule: %s\"}\n",
                r->sensor_name, r->sensor_name, r->threshold_unit, r->name, r->name);
        if (r->has_ai_gate) {
            fprintf(out, "    R_%s --> AI_%s[\"AI Gate: %s >= %.2f\"]\n",
                    r->name, r->name, r->schema_name, r->min_confidence);
            fprintf(out, "    AI_%s -->|OK| A_%s[\"Actuator: %s\"]\n",
                    r->name, r->on_actuator, r->on_actuator);
            fprintf(out, "    AI_%s -->|Low Conf| AL_%s[\"ALERT: Manual Check\"]\n",
                    r->name, r->name);
        } else {
            fprintf(out, "    R_%s --> A_%s[\"Actuator: %s\"]\n",
                    r->name, r->on_actuator, r->on_actuator);
        }
        if (r->has_failsafe) {
            const char *fs = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
            fprintf(out, "    R_%s -.->|Sensor Error| FS_%s[\"FAILSAFE: %s.off()\"]\n",
                    r->name, r->name, fs);
        }
    }
}

static int run_sim(const Program *p) {
    if (p->rule_count == 0) {
        fprintf(stderr, "error: no rules to simulate\n");
        return 1;
    }
    const Rule *r = &p->rules[0];
    double samples[] = {60, 50, 40, 30, 20, 35, 58, 95};
    bool ok[]        = {1,  1,  1,  1,  1,  1,  1,  1};
    double ring[8] = {0};
    int rlen = 0, ridx = 0;
    bool state_on = false;

    printf("=== karac sim: %s (sensor: %s [%s]) ===\n", r->name, r->sensor_name, r->threshold_unit);
    for (int t = 0; t < 8; t++) {
        double v = samples[t];
        double mean = 0, sd = 0, z = 0;
        if (rlen >= 3) {
            for (int i = 0; i < rlen; i++) mean += ring[i];
            mean /= rlen;
            for (int i = 0; i < rlen; i++) { double d = ring[i] - mean; sd += d * d; }
            sd = sqrt(sd / rlen);
            if (sd > 1e-6) z = fabs(v - mean) / sd;
        }
        ring[ridx] = v;
        ridx = (ridx + 1) % 8;
        if (rlen < 8) rlen++;

        if (v < r->threshold) state_on = true;
        else if (r->has_hysteresis && v >= r->off_threshold) state_on = false;
        else if (!r->has_hysteresis) state_on = false;

        printf("  t=%d  val=%5.1f  z=%4.2f%s  -> %s.%s\n",
               t, v, z, z > 2.0 ? " [ANOMALY]" : "          ",
               state_on ? r->on_actuator : r->off_actuator,
               state_on ? "on()" : "off()");
        (void)ok[t];
    }
    if (r->has_failsafe) {
        const char *fs = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
        printf("  t=8  val=  ERR  -> FAILSAFE: %s.off()\n", fs);
    }
    return 0;
}

static int run_init(const char *tmpl) {
    const char *fname = "main.kr";
    FILE *f = fopen(fname, "w");
    if (!f) {
        fprintf(stderr, "error: cannot create %s\n", fname);
        return 1;
    }
    if (strcmp(tmpl, "greenhouse") == 0) {
        fprintf(f, "unit Celsius\nunit Percent\n\nsensor suhu: Celsius @ modbus(addr: 1, reg: 0x01)\nactuator kipas: relay @ gpio(pin: 16)\n\nrule pendingin every 30s {\n    if suhu > 32C {\n        kipas.on(for: 120s)\n    } else {\n        kipas.off()\n    }\n} failsafe {\n    kipas.off()\n}\n");
    } else if (strcmp(tmpl, "plc-factory") == 0) {
        fprintf(f, "unit Bar\nunit RPM\n\nsensor tekanan: Bar @ modbus(addr: 2, reg: 0x10)\nactuator katup: relay @ gpio(pin: 22)\n\nrule pengaman_tekanan every 5s {\n    if tekanan > 8bar {\n        katup.on(for: 15s)\n    } else {\n        katup.off()\n    }\n} failsafe {\n    katup.off()\n}\n");
    } else {
        fprintf(f, "unit Percent\nunit Second\n\nsensor tanah: Percent @ modbus(addr: 1, reg: 0x10)\nactuator pompa: relay @ gpio(pin: 18)\n\nrule irigasi every 30s {\n    hysteresis 55\n    if tanah < 35%% {\n        pompa.on(for: 90s)\n    } else {\n        pompa.off()\n    }\n} failsafe {\n    pompa.off()\n}\n");
    }
    fclose(f);
    printf("Initialized %s from template '%s'\n", fname, tmpl);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("karac v0.5 - Kara (.kr) -> C99 / Arduino / ESP32 compiler\n\n");
        printf("Usage:\n");
        printf("  karac doctor                       Check local toolchain (cc, git, arduino-cli)\n");
        printf("  karac init --template=<name>       Create starter (irigasi, greenhouse, plc-factory)\n");
        printf("  karac check <file.kr>              Validate syntax, units & AI schemas\n");
        printf("  karac sim <file.kr>                Run hardware-in-the-loop simulation\n");
        printf("  karac graph <file.kr>              Emit Mermaid flowchart topology\n");
        printf("  karac emit-c <file.kr>             Emit standalone C99\n");
        printf("  karac emit-ino <file.kr>           Emit Arduino/ESP32 .ino sketch\n");
        printf("  karac build <file.kr> -o <out>     Compile .kr to native binary\n");
        return argc < 2 ? 1 : 0;
    }

    const char *cmd = argv[1];
    if (strcmp(cmd, "-v") == 0 || strcmp(cmd, "--version") == 0) {
        printf("karac 0.5.0\n");
        return 0;
    }
    if (strcmp(cmd, "doctor") == 0) {
        printf("karac doctor:\n");
        printf("  cc          : %s\n", system("command -v cc >/dev/null 2>&1") == 0 ? "OK" : "MISSING");
        printf("  git         : %s\n", system("command -v git >/dev/null 2>&1") == 0 ? "OK" : "MISSING");
        printf("  arduino-cli : %s\n", system("command -v arduino-cli >/dev/null 2>&1") == 0 ? "OK" : "optional (not installed)");
        return 0;
    }
    if (strcmp(cmd, "init") == 0) {
        const char *tmpl = "irigasi";
        if (argc >= 3 && strncmp(argv[2], "--template=", 11) == 0) tmpl = argv[2] + 11;
        return run_init(tmpl);
    }
    if (argc < 3) {
        fprintf(stderr, "error: missing input .kr file\n");
        return 1;
    }

    const char *input = argv[2];
    Program prog;
    memset(&prog, 0, sizeof(prog));
    if (parse_file(input, &prog) != 0) return 1;

    if (strcmp(cmd, "check") == 0) {
        printf("OK: %s (%d units, %d sensors, %d actuators, %d schemas, %d rules)\n",
               input, prog.unit_count, prog.sensor_count, prog.actuator_count, prog.schema_count, prog.rule_count);
        return 0;
    } else if (strcmp(cmd, "sim") == 0) {
        return run_sim(&prog);
    } else if (strcmp(cmd, "graph") == 0) {
        emit_graph(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-c") == 0) {
        emit_c(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-ino") == 0) {
        emit_ino(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "build") == 0) {
        const char *out_bin = "a.out";
        for (int i = 3; i < argc - 1; i++) {
            if (strcmp(argv[i], "-o") == 0) out_bin = argv[i + 1];
        }
        const char *tmp_c = "/tmp/kara_out.c";
        FILE *f = fopen(tmp_c, "w");
        if (!f) {
            fprintf(stderr, "error: cannot write temp C file\n");
            return 1;
        }
        emit_c(&prog, f);
        fclose(f);

        char sh_cmd[512];
        snprintf(sh_cmd, sizeof(sh_cmd), "cc -O2 %s -lm -o %s", tmp_c, out_bin);
        int rc = system(sh_cmd);
        remove(tmp_c);
        if (rc != 0) return 1;
        printf("Built native: %s\n", out_bin);
        return 0;
    }

    fprintf(stderr, "error: unknown command '%s'\n", cmd);
    return 1;
}
