#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ITEMS 64
#define MAX_ACTIONS 8
#define MAX_NAME 64

typedef struct {
    char name[MAX_NAME];
} Unit;

typedef struct {
    char name[MAX_NAME];
    char unit[MAX_NAME];
    char spec[128];
    int pin;
    bool has_pin;
    int addr;
    int reg;
} Sensor;

typedef struct {
    char name[MAX_NAME];
    char kind[MAX_NAME];
    char spec[128];
    int pin;
    bool has_pin;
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
    bool has_cond2;
    char logic_op[4];          /* "&&" or "||" */
    char sensor2_name[MAX_NAME];
    char op2[4];
    double threshold2;
    char threshold2_unit[MAX_NAME];
    bool has_hysteresis;
    double off_threshold;
    bool has_schedule;
    int sched_start_h;
    int sched_start_m;
    int sched_end_h;
    int sched_end_m;
    bool has_ai_gate;
    double min_confidence;
    char schema_name[MAX_NAME];
    char on_actuator[MAX_NAME];
    char off_actuator[MAX_NAME];
    char failsafe_actuator[MAX_NAME];
    int duration_s;
    char on_acts[MAX_ACTIONS][MAX_NAME];
    int on_durs[MAX_ACTIONS];
    int on_cnt;
    char off_acts[MAX_ACTIONS][MAX_NAME];
    int off_cnt;
    char fs_acts[MAX_ACTIONS][MAX_NAME];
    int fs_cnt;
    int line_no;
    bool has_failsafe;
} Rule;

typedef struct {
    Unit units[MAX_ITEMS];
    int unit_count;
    char externs[MAX_ITEMS][MAX_NAME];
    int extern_count;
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

static bool spec_has_pin(const char *spec) {
    return strstr(spec, "pin:") != NULL;
}

static int parse_int_field(const char *spec, const char *key, int fallback) {
    const char *p = strstr(spec, key);
    if (!p) return fallback;
    p += strlen(key);
    while (*p == ' ' || *p == '\t') p++;
    return (int)strtol(p, NULL, 0);
}

static unsigned long parse_interval_ms(const char *iv) {
    if (!iv || !iv[0]) return 1000UL;
    char *endp = NULL;
    long val = strtol(iv, &endp, 10);
    if (val <= 0) return 1000UL;
    if (endp && strcmp(endp, "ms") == 0) return (unsigned long)val;
    if (endp && strcmp(endp, "m") == 0) return (unsigned long)val * 60000UL;
    if (endp && strcmp(endp, "h") == 0) return (unsigned long)val * 3600000UL;
    return (unsigned long)val * 1000UL;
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

static bool g_json_mode = false;

static void write_json_str(FILE *out, const char *s) {
    fputc('"', out);
    for (const char *p = s ? s : ""; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') { fputc('\\', out); fputc((char)c, out); }
        else if (c == '\n') fputs("\\n", out);
        else if (c == '\r') fputs("\\r", out);
        else if (c == '\t') fputs("\\t", out);
        else fputc((char)c, out);
    }
    fputc('"', out);
}

static const char *hint_for_code(const char *code) {
    if (strcmp(code, "K001") == 0) return "declare the unit with 'unit <Name>' before referencing it in a sensor";
    if (strcmp(code, "K002") == 0) return "declare the sensor with 'sensor <name>: <Unit> @ ...' before using it in a rule";
    if (strcmp(code, "K003") == 0) return "match the threshold suffix (%, C, F, bar, psi, L, mL, W, pH, V, RPM, s) to the sensor unit";
    if (strcmp(code, "K004") == 0) return "declare the actuator with 'actuator <name>: relay|pwm @ gpio(pin: N)' before using it";
    if (strcmp(code, "K005") == 0) return "declare the schema with 'schema <Name>' before using it in ai_decide";
    if (strcmp(code, "K006") == 0) return "assign a unique GPIO pin to each sensor and actuator";
    if (strcmp(code, "K007") == 0) return "add a '} failsafe { <actuator>.off() }' block to every rule when using --strict";
    if (strcmp(code, "K008") == 0) return "remove the unused declaration or reference it inside a rule";
    return "check Kara syntax";
}

static void emit_diag(const char *code, const char *path, int line_no, const char *msg) {
    if (!g_json_mode) {
        fprintf(stderr, "error[%s] %s:%d: %s\n", code, path, line_no, msg);
        return;
    }
    fputs("{\"ok\":false,\"file\":", stdout);
    write_json_str(stdout, path);
    fputs(",\"diagnostics\":[{\"code\":", stdout);
    write_json_str(stdout, code);
    fputs(",\"file\":", stdout);
    write_json_str(stdout, path);
    fprintf(stdout, ",\"line\":%d,\"col\":1,\"message\":", line_no);
    write_json_str(stdout, msg);
    fputs(",\"hint\":", stdout);
    write_json_str(stdout, hint_for_code(code));
    fputs("}]}\n", stdout);
}

static int parse_file(const char *path, Program *p) {
    FILE *f = fopen(path, "r");
    if (!f) {
        char msg[256];
        snprintf(msg, sizeof(msg), "cannot open '%s'", path);
        if (g_json_mode) emit_diag("K000", path, 0, msg);
        else fprintf(stderr, "error: %s\n", msg);
        return 1;
    }

    char line[512];
    int line_no = 0;
    Rule *cur_rule = NULL;
    bool in_failsafe = false;
    bool in_block_comment = false;

    while (fgets(line, sizeof(line), f)) {
        line_no++;
        trim(line);
        if (in_block_comment) {
            if (strstr(line, "*/")) in_block_comment = false;
            continue;
        }
        if (line[0] == '/' && line[1] == '*') {
            if (!strstr(line + 2, "*/")) in_block_comment = true;
            continue;
        }
        if (line[0] == '\0' || (line[0] == '/' && line[1] == '/')) continue;

        if (strncmp(line, "unit ", 5) == 0) {
            char name[MAX_NAME];
            if (sscanf(line + 5, "%63s", name) == 1 && p->unit_count < MAX_ITEMS) {
                strncpy(p->units[p->unit_count++].name, name, MAX_NAME - 1);
            }
        } else if (strncmp(line, "extern ", 7) == 0) {
            char lib[MAX_NAME] = {0};
            if (sscanf(line + 7, "\"%63[^\"]\"", lib) == 1 && p->extern_count < MAX_ITEMS) {
                strncpy(p->externs[p->extern_count++], lib, MAX_NAME - 1);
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
                    char msg[256];
                    snprintf(msg, sizeof(msg), "undeclared unit '%s' for sensor '%s'", unit, name);
                    emit_diag("K001", path, line_no, msg);
                    fclose(f);
                    return 1;
                }
                if (p->sensor_count < MAX_ITEMS) {
                    int pin = parse_pin(spec, 34);
                    bool hpin = spec_has_pin(spec);
                    if (hpin) {
                        for (int i = 0; i < p->sensor_count; i++) {
                            if (p->sensors[i].has_pin && p->sensors[i].pin == pin) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), "duplicate GPIO pin %d for sensor '%s' (already used by sensor '%s')",
                                         pin, name, p->sensors[i].name);
                                emit_diag("K006", path, line_no, msg);
                                fclose(f);
                                return 1;
                            }
                        }
                        for (int i = 0; i < p->actuator_count; i++) {
                            if (p->actuators[i].has_pin && p->actuators[i].pin == pin) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), "duplicate GPIO pin %d for sensor '%s' (already used by actuator '%s')",
                                         pin, name, p->actuators[i].name);
                                emit_diag("K006", path, line_no, msg);
                                fclose(f);
                                return 1;
                            }
                        }
                    }
                    Sensor *s = &p->sensors[p->sensor_count++];
                    strncpy(s->name, name, MAX_NAME - 1);
                    strncpy(s->unit, unit, MAX_NAME - 1);
                    strncpy(s->spec, spec, sizeof(s->spec) - 1);
                    s->pin = pin;
                    s->has_pin = hpin;
                    s->addr = parse_int_field(spec, "addr:", strstr(spec, "bme280") ? 0x76 : 1);
                    s->reg = parse_int_field(spec, "reg:", 0x10);
                }
            }
        } else if (strncmp(line, "actuator ", 9) == 0) {
            char name[MAX_NAME], kind[MAX_NAME], spec[128] = {0};
            if (sscanf(line + 9, "%63[^:]: %63s @ %127[^\n]", name, kind, spec) >= 2) {
                trim(name);
                trim(kind);
                trim(spec);
                if (p->actuator_count < MAX_ITEMS) {
                    int pin = parse_pin(spec, 18);
                    bool hpin = spec_has_pin(spec);
                    if (hpin) {
                        for (int i = 0; i < p->sensor_count; i++) {
                            if (p->sensors[i].has_pin && p->sensors[i].pin == pin) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), "duplicate GPIO pin %d for actuator '%s' (already used by sensor '%s')",
                                         pin, name, p->sensors[i].name);
                                emit_diag("K006", path, line_no, msg);
                                fclose(f);
                                return 1;
                            }
                        }
                        for (int i = 0; i < p->actuator_count; i++) {
                            if (p->actuators[i].has_pin && p->actuators[i].pin == pin) {
                                char msg[256];
                                snprintf(msg, sizeof(msg), "duplicate GPIO pin %d for actuator '%s' (already used by actuator '%s')",
                                         pin, name, p->actuators[i].name);
                                emit_diag("K006", path, line_no, msg);
                                fclose(f);
                                return 1;
                            }
                        }
                    }
                    Actuator *a = &p->actuators[p->actuator_count++];
                    strncpy(a->name, name, MAX_NAME - 1);
                    strncpy(a->kind, kind, MAX_NAME - 1);
                    strncpy(a->spec, spec, sizeof(a->spec) - 1);
                    a->pin = pin;
                    a->has_pin = hpin;
                }
            }
        } else if (strncmp(line, "rule ", 5) == 0) {
            char name[MAX_NAME], interval[MAX_NAME];
            if (sscanf(line + 5, "%63s every %63s", name, interval) == 2 && p->rule_count < MAX_ITEMS) {
                cur_rule = &p->rules[p->rule_count++];
                memset(cur_rule, 0, sizeof(*cur_rule));
                strncpy(cur_rule->name, name, MAX_NAME - 1);
                strncpy(cur_rule->interval, interval, MAX_NAME - 1);
                cur_rule->line_no = line_no;
                in_failsafe = false;
            }
        } else if (cur_rule && strncmp(line, "hysteresis ", 11) == 0) {
            cur_rule->has_hysteresis = true;
            cur_rule->off_threshold = atof(line + 11);
        } else if (cur_rule && strncmp(line, "schedule ", 9) == 0) {
            int sh = 0, sm = 0, eh = 0, em = 0;
            if (sscanf(line + 9, "%d:%d-%d:%d", &sh, &sm, &eh, &em) == 4 &&
                sh >= 0 && sh <= 23 && sm >= 0 && sm <= 59 &&
                eh >= 0 && eh <= 23 && em >= 0 && em <= 59) {
                cur_rule->has_schedule = true;
                cur_rule->sched_start_h = sh;
                cur_rule->sched_start_m = sm;
                cur_rule->sched_end_h = eh;
                cur_rule->sched_end_m = em;
            }
        } else if (cur_rule && strncmp(line, "ai_decide ", 10) == 0) {
            char sname[MAX_NAME];
            double min_c = 0.80;
            if (sscanf(line + 10, "%63s min_confidence %lf", sname, &min_c) >= 1) {
                if (!has_schema(p, sname)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "undeclared schema '%s'", sname);
                    emit_diag("K005", path, line_no, msg);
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
            char lop[4] = {0}, s2name[MAX_NAME] = {0}, op2[4] = {0}, val2_str[32] = {0};
            int n = sscanf(line + 3, "%63s %3s %31s %3s %63s %3s %31s",
                           sname, op, val_str, lop, s2name, op2, val2_str);
            if (n >= 3) {
                const Sensor *s = find_sensor(p, sname);
                if (!s) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "unknown sensor '%s'", sname);
                    emit_diag("K002", path, line_no, msg);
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
                    char msg[256];
                    snprintf(msg, sizeof(msg), "unit mismatch for sensor '%s' (expected %s, got %s)",
                             sname, s->unit, cur_rule->threshold_unit);
                    emit_diag("K003", path, line_no, msg);
                    fclose(f);
                    return 1;
                }
                if (n >= 7 && (strcmp(lop, "&&") == 0 || strcmp(lop, "||") == 0)) {
                    const Sensor *s2 = find_sensor(p, s2name);
                    if (!s2) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "unknown sensor '%s'", s2name);
                        emit_diag("K002", path, line_no, msg);
                        fclose(f);
                        return 1;
                    }
                    char *endp2 = NULL;
                    double th2 = strtod(val2_str, &endp2);
                    const char *u2 = suffix_to_unit(endp2, s2->unit);
                    if (strcmp(u2, s2->unit) != 0) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "unit mismatch for sensor '%s' (expected %s, got %s)",
                                 s2name, s2->unit, u2);
                        emit_diag("K003", path, line_no, msg);
                        fclose(f);
                        return 1;
                    }
                    cur_rule->has_cond2 = true;
                    strncpy(cur_rule->logic_op, lop, sizeof(cur_rule->logic_op) - 1);
                    strncpy(cur_rule->sensor2_name, s2name, MAX_NAME - 1);
                    strncpy(cur_rule->op2, op2, sizeof(cur_rule->op2) - 1);
                    cur_rule->threshold2 = th2;
                    strncpy(cur_rule->threshold2_unit, u2, MAX_NAME - 1);
                }
            }
        } else if (cur_rule && strstr(line, ".on(")) {
            char aname[MAX_NAME];
            int dur = 0;
            if (sscanf(line, "%63[^.].on(for: %ds)", aname, &dur) >= 1) {
                trim(aname);
                if (!find_actuator(p, aname)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "unknown actuator '%s'", aname);
                    emit_diag("K004", path, line_no, msg);
                    fclose(f);
                    return 1;
                }
                if (!cur_rule->on_actuator[0]) {
                    strncpy(cur_rule->on_actuator, aname, MAX_NAME - 1);
                    cur_rule->duration_s = dur;
                }
                if (cur_rule->on_cnt < MAX_ACTIONS) {
                    strncpy(cur_rule->on_acts[cur_rule->on_cnt], aname, MAX_NAME - 1);
                    cur_rule->on_durs[cur_rule->on_cnt] = dur;
                    cur_rule->on_cnt++;
                }
            }
        } else if (cur_rule && strstr(line, ".off()")) {
            char aname[MAX_NAME];
            if (sscanf(line, "%63[^.].off()", aname) == 1) {
                trim(aname);
                if (!find_actuator(p, aname)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "unknown actuator '%s'", aname);
                    emit_diag("K004", path, line_no, msg);
                    fclose(f);
                    return 1;
                }
                if (in_failsafe) {
                    if (!cur_rule->failsafe_actuator[0])
                        strncpy(cur_rule->failsafe_actuator, aname, MAX_NAME - 1);
                    if (cur_rule->fs_cnt < MAX_ACTIONS)
                        strncpy(cur_rule->fs_acts[cur_rule->fs_cnt++], aname, MAX_NAME - 1);
                } else {
                    if (!cur_rule->off_actuator[0])
                        strncpy(cur_rule->off_actuator, aname, MAX_NAME - 1);
                    if (cur_rule->off_cnt < MAX_ACTIONS)
                        strncpy(cur_rule->off_acts[cur_rule->off_cnt++], aname, MAX_NAME - 1);
                }
            }
        }
    }

    fclose(f);
    return 0;
}

static void emit_c(const Program *p, FILE *out) {
    fprintf(out, "/* Generated by karac v0.7.0 (Kara -> C99) */\n");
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

        if (r->has_cond2) {
            fprintf(out, "    if (mock_val %s %.2f %s mock_val %s %.2f) action = \"%s.on(for:%ds)\";\n",
                    r->op, r->threshold, r->logic_op, r->op2, r->threshold2, r->on_actuator, r->duration_s);
        } else {
            fprintf(out, "    if (mock_val %s %.2f) action = \"%s.on(for:%ds)\";\n",
                    r->op, r->threshold, r->on_actuator, r->duration_s);
        }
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

static void emit_sensor_read_ino(FILE *out, const Sensor *s, const char *vname, const char *okname) {
    if (strstr(s->spec, "dht22")) {
        fprintf(out, "  float %s = %s;\n", vname,
                strcmp(s->unit, "Percent") == 0 ? "dht.readHumidity()" : "dht.readTemperature()");
        fprintf(out, "  bool %s = !isnan(%s);\n", okname, vname);
    } else if (strstr(s->spec, "bme280")) {
        if (strcmp(s->unit, "Bar") == 0)
            fprintf(out, "  float %s = bme.readPressure() / 100000.0f;\n", vname);
        else if (strcmp(s->unit, "Percent") == 0)
            fprintf(out, "  float %s = bme.readHumidity();\n", vname);
        else
            fprintf(out, "  float %s = bme.readTemperature();\n", vname);
        fprintf(out, "  bool %s = !isnan(%s);\n", okname, vname);
    } else if (strstr(s->spec, "modbus")) {
        fprintf(out, "  float %s = 0.0f;\n", vname);
        fprintf(out, "  node.begin(%d, Serial);\n", s->addr);
        fprintf(out, "  bool %s = (node.readHoldingRegisters(0x%X, 1) == node.ku8MBSuccess);\n", okname, s->reg);
        fprintf(out, "  if (%s) %s = (float)node.getResponseBuffer(0);\n", okname, vname);
    } else {
        fprintf(out, "  int raw_%s = analogRead(%d);\n", s->name, s->pin);
        fprintf(out, "  float %s = (raw_%s / 4095.0f) * 100.0f;\n", vname, s->name);
        fprintf(out, "  bool %s = true;\n", okname);
    }
}

static void emit_ino(const Program *p, FILE *out) {
    bool use_dht = false, use_bme = false, use_modbus = false;
    int dht_pin = 4, bme_addr = 0x76, mb_addr = 1;
    for (int i = 0; i < p->sensor_count; i++) {
        if (strstr(p->sensors[i].spec, "dht22")) { use_dht = true; dht_pin = p->sensors[i].pin; }
        if (strstr(p->sensors[i].spec, "bme280")) { use_bme = true; bme_addr = p->sensors[i].addr; }
        if (strstr(p->sensors[i].spec, "modbus")) { use_modbus = true; mb_addr = p->sensors[i].addr; }
    }

    fprintf(out, "// Generated by karac v1.1.1 (Kara -> Arduino/ESP32)\n");
    fprintf(out, "#include <math.h>\n");
    for (int i = 0; i < p->extern_count; i++) {
        fprintf(out, "#include <%s>\n", p->externs[i]);
    }
    fprintf(out, "#ifdef ESP32\n#include <esp_task_wdt.h>\n#endif\n");
    if (use_dht) fprintf(out, "#include <DHT.h>\n#define DHT_PIN %d\nDHT dht(DHT_PIN, DHT22);\n", dht_pin);
    if (use_bme) fprintf(out, "#include <Wire.h>\n#include <Adafruit_BME280.h>\nAdafruit_BME280 bme;\n");
    if (use_modbus) fprintf(out, "#include <ModbusMaster.h>\nModbusMaster node;\n");
    for (int i = 0; i < p->actuator_count; i++) {
        fprintf(out, "const int PIN_%s = %d;\n", p->actuators[i].name, p->actuators[i].pin);
        fprintf(out, "bool state_%s = false;\n", p->actuators[i].name);
        fprintf(out, "unsigned long offAt_%s = 0;\n", p->actuators[i].name);
    }
    for (int i = 0; i < p->rule_count; i++) {
        fprintf(out, "unsigned long lastTick_%d = 0;\n", i);
    }

    fprintf(out, "\nvoid setup() {\n  Serial.begin(115200);\n");
    fprintf(out, "#ifdef ESP32\n  esp_task_wdt_init(10, true);\n  esp_task_wdt_add(NULL);\n#endif\n");
    if (use_dht) fprintf(out, "  dht.begin();\n");
    if (use_bme) fprintf(out, "  Wire.begin();\n  bme.begin(0x%X);\n", bme_addr);
    if (use_modbus) fprintf(out, "  node.begin(%d, Serial);\n", mb_addr);
    for (int i = 0; i < p->actuator_count; i++) {
        fprintf(out, "  pinMode(PIN_%s, OUTPUT);\n  digitalWrite(PIN_%s, LOW);\n",
                p->actuators[i].name, p->actuators[i].name);
    }
    fprintf(out, "}\n\nvoid loop() {\n");
    fprintf(out, "#ifdef ESP32\n  esp_task_wdt_reset();\n#endif\n");
    fprintf(out, "  unsigned long now = millis();\n");

    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        unsigned long iv_ms = parse_interval_ms(r->interval);
        const Sensor *s1 = find_sensor(p, r->sensor_name);
        const Sensor *s2 = r->has_cond2 ? find_sensor(p, r->sensor2_name) : NULL;
        const Actuator *on_a = find_actuator(p, r->on_actuator);
        const char *fs_name = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
        bool is_pwm = on_a && strcmp(on_a->kind, "pwm") == 0;

        fprintf(out, "\n  // Rule: %s (every %s)\n", r->name, r->interval);
        fprintf(out, "  if (now - lastTick_%d >= %luUL) {\n    lastTick_%d = now;\n", i, iv_ms, i);
        if (s1) emit_sensor_read_ino(out, s1, "val1", "ok1");
        else fprintf(out, "    float val1 = 0.0f; bool ok1 = false;\n");
        if (s2) emit_sensor_read_ino(out, s2, "val2", "ok2");

        fprintf(out, "    if (!ok1%s) {\n", s2 ? " || !ok2" : "");
        if (r->fs_cnt > 0) {
            for (int a = 0; a < r->fs_cnt; a++) {
                const Actuator *fa = find_actuator(p, r->fs_acts[a]);
                bool fpwm = fa && strcmp(fa->kind, "pwm") == 0;
                fprintf(out, "      state_%s = false;\n", r->fs_acts[a]);
                fprintf(out, "      %s(PIN_%s, %s); // FAILSAFE\n",
                        fpwm ? "analogWrite" : "digitalWrite", r->fs_acts[a], fpwm ? "0" : "LOW");
            }
        } else if (fs_name[0]) {
            fprintf(out, "      state_%s = false;\n", fs_name);
            fprintf(out, "      %s(PIN_%s, %s); // FAILSAFE\n",
                    is_pwm ? "analogWrite" : "digitalWrite", fs_name, is_pwm ? "0" : "LOW");
        }
        fprintf(out, "      Serial.println(\"{\\\"rule\\\":\\\"%s\\\",\\\"status\\\":\\\"failsafe\\\"}\");\n", r->name);
        fprintf(out, "    } else {\n");
        if (s2) {
            fprintf(out, "      if (val1 %s %.2f %s val2 %s %.2f) {\n",
                    r->op, r->threshold, r->logic_op, r->op2, r->threshold2);
        } else {
            fprintf(out, "      if (val1 %s %.2f) {\n", r->op, r->threshold);
        }
        for (int a = 0; a < r->on_cnt; a++) {
            fprintf(out, "        state_%s = true;\n", r->on_acts[a]);
            if (r->on_durs[a] > 0) {
                fprintf(out, "        offAt_%s = now + %luUL;\n", r->on_acts[a], (unsigned long)r->on_durs[a] * 1000UL);
            }
        }
        if (r->has_hysteresis) {
            const char *off_cmp = (strcmp(r->op, ">") == 0 || strcmp(r->op, ">=") == 0) ? "<=" : ">=";
            fprintf(out, "      } else if (val1 %s %.2f) {\n", off_cmp, r->off_threshold);
            for (int a = 0; a < r->off_cnt; a++)
                fprintf(out, "        state_%s = false; // hysteresis\n", r->off_acts[a]);
        } else {
            fprintf(out, "      } else {\n");
            for (int a = 0; a < r->off_cnt; a++)
                fprintf(out, "        state_%s = false;\n", r->off_acts[a]);
        }
        fprintf(out, "      }\n");
        for (int a = 0; a < r->on_cnt; a++) {
            const Actuator *oa = find_actuator(p, r->on_acts[a]);
            bool opwm = oa && strcmp(oa->kind, "pwm") == 0;
            fprintf(out, "      %s(PIN_%s, state_%s ? %s : %s);\n",
                    opwm ? "analogWrite" : "digitalWrite", r->on_acts[a], r->on_acts[a],
                    opwm ? "255" : "HIGH", opwm ? "0" : "LOW");
        }
        fprintf(out, "      Serial.print(\"{\\\"rule\\\":\\\"%s\\\",\\\"value\\\":\"); Serial.print(val1); Serial.print(\",\\\"status\\\":\\\"ok\\\",\\\"on\\\":\"); Serial.print(state_%s ? \"true\" : \"false\"); Serial.println(\"}\");\n",
                r->name, r->on_actuator);
        fprintf(out, "    }\n  }\n");
        for (int a = 0; a < r->on_cnt; a++) {
            if (r->on_durs[a] > 0) {
                const Actuator *oa = find_actuator(p, r->on_acts[a]);
                bool opwm = oa && strcmp(oa->kind, "pwm") == 0;
                fprintf(out, "  if (state_%s && offAt_%s > 0 && now >= offAt_%s) { state_%s = false; offAt_%s = 0; %s(PIN_%s, %s); }\n",
                        r->on_acts[a], r->on_acts[a], r->on_acts[a], r->on_acts[a], r->on_acts[a],
                        opwm ? "analogWrite" : "digitalWrite", r->on_acts[a], opwm ? "0" : "LOW");
            }
        }
    }
    fprintf(out, "}\n");
}

static void emit_ino_header(const Program *p, FILE *out) {
    fprintf(out, "// Generated by karac v1.1.1 — Drop-in Arduino/ESP32 header (kara_rules.h)\n");
    fprintf(out, "// Use alongside any Arduino library (#include <WiFi.h>, PubSubClient, etc.)\n");
    fprintf(out, "#ifndef KARA_RULES_H\n#define KARA_RULES_H\n#include <stdbool.h>\n#include <math.h>\n\n");
    for (int i = 0; i < p->extern_count; i++) {
        fprintf(out, "#include <%s>\n", p->externs[i]);
    }
    if (p->extern_count > 0) fputc('\n', out);
    fprintf(out, "typedef struct {\n    bool active;\n    bool failsafe;\n    unsigned long off_at_ms;\n");
    for (int i = 0; i < p->actuator_count; i++) {
        fprintf(out, "    bool %s;\n    unsigned long off_at_%s;\n",
                p->actuators[i].name, p->actuators[i].name);
    }
    fprintf(out, "} KaraState;\n\n");

    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        if (r->has_cond2) {
            fprintf(out, "static inline bool kara_eval_%s(KaraState *st, double val1, bool ok1, double val2, bool ok2, unsigned long now_ms) {\n", r->name);
            fprintf(out, "    if (!ok1 || !ok2 || isnan(val1) || isnan(val2)) {\n");
        } else {
            fprintf(out, "static inline bool kara_eval_%s(KaraState *st, double val1, bool ok1, unsigned long now_ms) {\n", r->name);
            fprintf(out, "    if (!ok1 || isnan(val1)) {\n");
        }
        fprintf(out, "        st->active = false; st->failsafe = true; st->off_at_ms = 0;\n");
        for (int a = 0; a < r->fs_cnt; a++) {
            fprintf(out, "        st->%s = false; st->off_at_%s = 0;\n", r->fs_acts[a], r->fs_acts[a]);
        }
        fprintf(out, "        return false;\n    }\n");
        fprintf(out, "    st->failsafe = false;\n");
        if (r->has_cond2) {
            fprintf(out, "    if (val1 %s %.2f %s val2 %s %.2f) {\n",
                    r->op, r->threshold, r->logic_op, r->op2, r->threshold2);
        } else {
            fprintf(out, "    if (val1 %s %.2f) {\n", r->op, r->threshold);
        }
        fprintf(out, "        st->active = true;\n");
        if (r->duration_s > 0) {
            fprintf(out, "        st->off_at_ms = now_ms + %luUL;\n", (unsigned long)r->duration_s * 1000UL);
        }
        for (int a = 0; a < r->on_cnt; a++) {
            fprintf(out, "        st->%s = true;\n", r->on_acts[a]);
            if (r->on_durs[a] > 0) {
                fprintf(out, "        st->off_at_%s = now_ms + %luUL;\n",
                        r->on_acts[a], (unsigned long)r->on_durs[a] * 1000UL);
            }
        }
        if (r->has_hysteresis) {
            const char *off_cmp = (strcmp(r->op, ">") == 0 || strcmp(r->op, ">=") == 0) ? "<=" : ">=";
            fprintf(out, "    } else if (val1 %s %.2f) {\n        st->active = false; st->off_at_ms = 0;\n", off_cmp, r->off_threshold);
            for (int a = 0; a < r->off_cnt; a++) {
                fprintf(out, "        st->%s = false; st->off_at_%s = 0;\n", r->off_acts[a], r->off_acts[a]);
            }
        } else {
            fprintf(out, "    } else {\n        st->active = false; st->off_at_ms = 0;\n");
            for (int a = 0; a < r->off_cnt; a++) {
                fprintf(out, "        st->%s = false; st->off_at_%s = 0;\n", r->off_acts[a], r->off_acts[a]);
            }
        }
        fprintf(out, "    }\n");
        if (r->duration_s > 0) {
            fprintf(out, "    if (st->active && st->off_at_ms > 0 && now_ms >= st->off_at_ms) { st->active = false; st->off_at_ms = 0; }\n");
        }
        for (int a = 0; a < r->on_cnt; a++) {
            if (r->on_durs[a] > 0) {
                fprintf(out, "    if (st->%s && st->off_at_%s > 0 && now_ms >= st->off_at_%s) { st->%s = false; st->off_at_%s = 0; }\n",
                        r->on_acts[a], r->on_acts[a], r->on_acts[a], r->on_acts[a], r->on_acts[a]);
            }
        }
        fprintf(out, "    return st->active;\n}\n\n");
    }
    fprintf(out, "#endif // KARA_RULES_H\n");
}

static const char *st_op(const char *op) {
    if (strcmp(op, "==") == 0) return "=";
    if (strcmp(op, "!=") == 0) return "<>";
    return op;
}

static void emit_st(const Program *p, FILE *out) {
    fprintf(out, "(* Generated by karac v1.1.1 — IEC 61131-3 Structured Text (PLC) *)\n");
    fprintf(out, "PROGRAM KaraMain\nVAR\n");
    for (int i = 0; i < p->sensor_count; i++) {
        fprintf(out, "    %s : REAL := 0.0; (* %s @ %s *)\n",
                p->sensors[i].name, p->sensors[i].unit, p->sensors[i].spec);
        fprintf(out, "    %s_ok : BOOL := TRUE;\n", p->sensors[i].name);
    }
    for (int i = 0; i < p->actuator_count; i++) {
        fprintf(out, "    %s : BOOL := FALSE; (* %s @ %s *)\n",
                p->actuators[i].name, p->actuators[i].kind, p->actuators[i].spec);
    }
    fprintf(out, "END_VAR\n\n");

    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        const char *fs = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
        fprintf(out, "(* Rule: %s every %s *)\n", r->name, r->interval);
        if (r->has_schedule) {
            fprintf(out, "(* Schedule window: %02d:%02d-%02d:%02d *)\n",
                    r->sched_start_h, r->sched_start_m, r->sched_end_h, r->sched_end_m);
        }
        if (r->has_cond2) {
            fprintf(out, "IF NOT (%s_ok AND %s_ok) THEN\n", r->sensor_name, r->sensor2_name);
        } else {
            fprintf(out, "IF NOT %s_ok THEN\n", r->sensor_name);
        }
        if (r->fs_cnt > 0) {
            for (int a = 0; a < r->fs_cnt; a++)
                fprintf(out, "    %s := FALSE; (* FAILSAFE *)\n", r->fs_acts[a]);
        } else if (fs[0]) {
            fprintf(out, "    %s := FALSE; (* FAILSAFE *)\n", fs);
        }
        if (r->has_cond2) {
            const char *lop = strcmp(r->logic_op, "||") == 0 ? "OR" : "AND";
            fprintf(out, "ELSIF (%s %s %.2f) %s (%s %s %.2f) THEN\n",
                    r->sensor_name, st_op(r->op), r->threshold, lop,
                    r->sensor2_name, st_op(r->op2), r->threshold2);
        } else {
            fprintf(out, "ELSIF %s %s %.2f THEN\n", r->sensor_name, st_op(r->op), r->threshold);
        }
        for (int a = 0; a < r->on_cnt; a++)
            fprintf(out, "    %s := TRUE;\n", r->on_acts[a]);
        if (r->has_hysteresis) {
            const char *off_cmp = (strcmp(r->op, ">") == 0 || strcmp(r->op, ">=") == 0) ? "<=" : ">=";
            fprintf(out, "ELSIF %s %s %.2f THEN\n", r->sensor_name, off_cmp, r->off_threshold);
            for (int a = 0; a < r->off_cnt; a++)
                fprintf(out, "    %s := FALSE; (* hysteresis *)\n", r->off_acts[a]);
        } else {
            fprintf(out, "ELSE\n");
            for (int a = 0; a < r->off_cnt; a++)
                fprintf(out, "    %s := FALSE;\n", r->off_acts[a]);
        }
        fprintf(out, "END_IF;\n\n");
    }
    fprintf(out, "END_PROGRAM\n");
}

static void emit_graph(const Program *p, FILE *out) {
    fprintf(out, "flowchart LR\n");
    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        fprintf(out, "    S_%s[\"Sensor: %s (%s)\"] --> R_%s{\"Rule: %s\"}\n",
                r->sensor_name, r->sensor_name, r->threshold_unit, r->name, r->name);
        if (r->has_cond2) {
            fprintf(out, "    S_%s[\"Sensor: %s (%s)\"] --> R_%s\n",
                    r->sensor2_name, r->sensor2_name, r->threshold2_unit, r->name);
        }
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

static bool eval_cmp(double v, const char *op, double th) {
    if (strcmp(op, "<") == 0) return v < th;
    if (strcmp(op, "<=") == 0) return v <= th;
    if (strcmp(op, ">") == 0) return v > th;
    if (strcmp(op, ">=") == 0) return v >= th;
    if (strcmp(op, "==") == 0) return fabs(v - th) < 1e-6;
    if (strcmp(op, "!=") == 0) return fabs(v - th) >= 1e-6;
    return v < th;
}

static int run_sim(const Program *p, bool as_json) {
    if (p->rule_count == 0) {
        if (as_json) printf("{\"ok\":false,\"error\":\"no rules to simulate\"}\n");
        else fprintf(stderr, "error: no rules to simulate\n");
        return 1;
    }
    const Rule *r = &p->rules[0];
    bool gt_mode = (strcmp(r->op, ">") == 0 || strcmp(r->op, ">=") == 0);
    double samples[] = {60, 50, 40, 30, 20, 35, 58, 95};
    double ring[8] = {0};
    int rlen = 0, ridx = 0;
    bool state_on = false;

    if (as_json) {
        fputs("{\"ok\":true,\"rule\":", stdout);
        write_json_str(stdout, r->name);
        fputs(",\"sensor\":", stdout);
        write_json_str(stdout, r->sensor_name);
        fputs(",\"unit\":", stdout);
        write_json_str(stdout, r->threshold_unit);
        fputs(",\"ticks\":[", stdout);
    } else {
        printf("=== karac sim: %s (sensor: %s [%s]) ===\n", r->name, r->sensor_name, r->threshold_unit);
    }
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

        if (eval_cmp(v, r->op, r->threshold)) state_on = true;
        else if (r->has_hysteresis && (gt_mode ? v <= r->off_threshold : v >= r->off_threshold)) state_on = false;
        else if (!r->has_hysteresis) state_on = false;

        const char *act_name = state_on ? r->on_actuator : r->off_actuator;
        const char *act_fn = state_on ? "on()" : "off()";
        if (as_json) {
            if (t > 0) fputc(',', stdout);
            fprintf(stdout, "{\"t\":%d,\"value\":%.1f,\"zscore\":%.2f,\"anomaly\":%s,\"action\":\"%s.%s\"}",
                    t, v, z, z > 2.0 ? "true" : "false", act_name, act_fn);
        } else {
            printf("  t=%d  val=%5.1f  z=%4.2f%s  -> %s.%s\n",
                   t, v, z, z > 2.0 ? " [ANOMALY]" : "          ", act_name, act_fn);
        }
    }
    if (r->has_failsafe) {
        const char *fs = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
        if (as_json) {
            fprintf(stdout, ",{\"t\":8,\"value\":null,\"zscore\":0.00,\"anomaly\":false,\"failsafe\":true,\"action\":\"%s.off()\"}", fs);
        } else {
            printf("  t=8  val=  ERR  -> FAILSAFE: %s.off()\n", fs);
        }
    }
    if (as_json) fputs("]}\n", stdout);
    return 0;
}

static int run_fmt(const char *path, bool check_only, bool to_stdout) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "error: cannot open '%s'\n", path);
        return 1;
    }
    char *orig = malloc(65536);
    char *out = malloc(65536);
    if (!orig || !out) { fclose(f); free(orig); free(out); return 1; }
    size_t n = fread(orig, 1, 65535, f);
    orig[n] = '\0';
    fclose(f);

    int indent = 0;
    size_t olen = 0;
    char *p = orig;
    while (*p && olen + 512 < 65535) {
        char line[512];
        size_t ll = 0;
        while (*p && *p != '\n' && ll + 1 < sizeof(line)) line[ll++] = *p++;
        if (*p == '\n') p++;
        line[ll] = '\0';
        trim(line);
        if (line[0] == '\0') {
            if (olen > 0 && !(olen >= 2 && out[olen - 1] == '\n' && out[olen - 2] == '\n'))
                out[olen++] = '\n';
            continue;
        }
        if (line[0] == '}' && indent > 0) indent--;
        for (int i = 0; i < indent; i++) {
            memcpy(out + olen, "    ", 4);
            olen += 4;
        }
        size_t tl = strlen(line);
        memcpy(out + olen, line, tl);
        olen += tl;
        out[olen++] = '\n';
        if (line[tl - 1] == '{') indent++;
    }
    out[olen] = '\0';

    if (to_stdout) {
        fputs(out, stdout);
        free(orig); free(out);
        return 0;
    }
    if (check_only) {
        bool same = (strcmp(orig, out) == 0);
        if (!same) fprintf(stderr, "fmt: %s needs formatting\n", path);
        free(orig); free(out);
        return same ? 0 : 1;
    }
    FILE *wf = fopen(path, "w");
    if (!wf) { free(orig); free(out); return 1; }
    fputs(out, wf);
    fclose(wf);
    printf("Formatted: %s\n", path);
    free(orig); free(out);
    return 0;
}

static void emit_outline(const Program *p, const char *path, bool as_json) {
    if (as_json) {
        fputs("{\"file\":", stdout);
        write_json_str(stdout, path);
        fputs(",\"units\":[", stdout);
        for (int i = 0; i < p->unit_count; i++) {
            if (i > 0) fputc(',', stdout);
            write_json_str(stdout, p->units[i].name);
        }
        fputs("],\"sensors\":[", stdout);
        for (int i = 0; i < p->sensor_count; i++) {
            if (i > 0) fputc(',', stdout);
            fputs("{\"name\":", stdout);
            write_json_str(stdout, p->sensors[i].name);
            fputs(",\"unit\":", stdout);
            write_json_str(stdout, p->sensors[i].unit);
            fputs(",\"spec\":", stdout);
            write_json_str(stdout, p->sensors[i].spec);
            fputc('}', stdout);
        }
        fputs("],\"actuators\":[", stdout);
        for (int i = 0; i < p->actuator_count; i++) {
            if (i > 0) fputc(',', stdout);
            fputs("{\"name\":", stdout);
            write_json_str(stdout, p->actuators[i].name);
            fputs(",\"kind\":", stdout);
            write_json_str(stdout, p->actuators[i].kind);
            fputc('}', stdout);
        }
        fputs("],\"schemas\":[", stdout);
        for (int i = 0; i < p->schema_count; i++) {
            if (i > 0) fputc(',', stdout);
            write_json_str(stdout, p->schemas[i].name);
        }
        fputs("],\"rules\":[", stdout);
        for (int i = 0; i < p->rule_count; i++) {
            const Rule *r = &p->rules[i];
            if (i > 0) fputc(',', stdout);
            fputs("{\"name\":", stdout);
            write_json_str(stdout, r->name);
            fputs(",\"every\":", stdout);
            write_json_str(stdout, r->interval);
            fputs(",\"sensor\":", stdout);
            write_json_str(stdout, r->sensor_name);
            fprintf(stdout, ",\"compound\":%s,\"failsafe\":%s}",
                    r->has_cond2 ? "true" : "false", r->has_failsafe ? "true" : "false");
        }
        fputs("]}\n", stdout);
        return;
    }
    printf("file: %s\n", path);
    for (int i = 0; i < p->unit_count; i++) printf("unit %s\n", p->units[i].name);
    for (int i = 0; i < p->sensor_count; i++) printf("sensor %s: %s @ %s\n", p->sensors[i].name, p->sensors[i].unit, p->sensors[i].spec);
    for (int i = 0; i < p->actuator_count; i++) printf("actuator %s: %s @ %s\n", p->actuators[i].name, p->actuators[i].kind, p->actuators[i].spec);
    for (int i = 0; i < p->schema_count; i++) printf("schema %s\n", p->schemas[i].name);
    for (int i = 0; i < p->rule_count; i++) printf("rule %s every %s\n", p->rules[i].name, p->rules[i].interval);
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

static void emit_twin(const Program *p, FILE *out) {
    fprintf(out, "<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n");
    fprintf(out, "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n");
    fprintf(out, "<title>Kara Digital Twin</title>\n");
    fprintf(out, "<style>body{font-family:system-ui,sans-serif;background:#0f172a;color:#e2e8f0;max-width:760px;margin:2rem auto;padding:0 1rem}h1{font-size:1.3rem;margin:0 0 .25rem}.sub{color:#94a3b8;font-size:.85rem;margin-bottom:1.5rem}.card{background:#1e293b;border:1px solid #334155;border-radius:10px;padding:1rem;margin-bottom:1rem}.row{display:flex;justify-content:space-between;align-items:center;gap:1rem;margin:.5rem 0}input[type=range]{flex:1}.badge{padding:.2rem .6rem;border-radius:999px;font-size:.75rem;font-weight:700}.on{background:#16a34a;color:#fff}.off{background:#334155;color:#cbd5e1}.fs{background:#dc2626;color:#fff}</style>\n");
    fprintf(out, "</head>\n<body>\n<h1>Kara Digital Twin</h1>\n");
    fprintf(out, "<div class=\"sub\">%d sensor(s) &middot; %d actuator(s) &middot; %d rule(s) &middot; offline standalone HTML</div>\n", p->sensor_count, p->actuator_count, p->rule_count);
    fprintf(out, "<div class=\"card\"><strong>Sensors &amp; Time</strong>\n");
    fprintf(out, "<div class=\"row\"><label>Clock <span id=\"t_val\">12:00</span></label><input id=\"clock\" type=\"range\" min=\"0\" max=\"1439\" value=\"720\" oninput=\"evalAll()\"></div>\n");
    fprintf(out, "<div class=\"row\"><label><input id=\"fault\" type=\"checkbox\" onchange=\"evalAll()\"> Simulate sensor fault (NaN / failsafe)</label></div>\n");
    for (int i = 0; i < p->sensor_count; i++) {
        fprintf(out, "<div class=\"row\"><label>%s (%s) <span id=\"sv_%d\">25</span></label><input id=\"s_%d\" type=\"range\" min=\"0\" max=\"100\" value=\"25\" oninput=\"evalAll()\"></div>\n",
                p->sensors[i].name, p->sensors[i].unit, i, i);
    }
    fprintf(out, "</div>\n<div class=\"card\"><strong>Rules &amp; Actuators</strong><div id=\"out\"></div></div>\n");
    fprintf(out, "<script>\nconst RULES = [\n");
    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        int sidx = 0;
        for (int s = 0; s < p->sensor_count; s++) if (strcmp(p->sensors[s].name, r->sensor_name) == 0) sidx = s;
        fprintf(out, "{name:\"%s\",sidx:%d,op:\"%s\",th:%.2f,hyst:%s,off:%.2f,sched:%s,ss:%d,se:%d,fs:%s,on:\"%s\"},\n",
                r->name, sidx, r->op[0] ? r->op : ">", r->threshold,
                r->has_hysteresis ? "true" : "false", r->off_threshold,
                r->has_schedule ? "true" : "false",
                r->sched_start_h * 60 + r->sched_start_m,
                r->sched_end_h * 60 + r->sched_end_m,
                r->has_failsafe ? "true" : "false",
                r->on_cnt > 0 ? r->on_acts[0] : (r->on_actuator[0] ? r->on_actuator : "actuator"));
    }
    fprintf(out, "];\nfunction cmp(v,op,t){return op==='>'?v>t:op==='>='?v>=t:op==='<'?v<t:op==='<='?v<=t:v===t;}\n");
    fprintf(out, "function inWin(m,s,e){return s<=e?(m>=s&&m<=e):(m>=s||m<=e);}\n");
    fprintf(out, "function evalAll(){const m=+clock.value,hh=String(m/60|0).padStart(2,'0'),mm=String(m%%60).padStart(2,'0');t_val.textContent=hh+':'+mm;const flt=fault.checked;let html='';\n");
    fprintf(out, "document.querySelectorAll('[id^=s_]').forEach(el=>{const id=el.id.split('_')[1];document.getElementById('sv_'+id).textContent=el.value;});\n");
    fprintf(out, "for(const r of RULES){const v=+document.getElementById('s_'+r.sidx).value;let cls='off',lbl='OFF';if(flt){cls='fs';lbl='FAILSAFE';}else if(r.sched&&!inWin(m,r.ss,r.se)){cls='off';lbl='OUT OF SCHEDULE';}else if(cmp(v,r.op,r.th)){cls='on';lbl=r.on+'.on()';}\n");
    fprintf(out, "html+=`<div class=\"row\"><span>${r.name} (${v} ${r.op} ${r.th})</span><span class=\"badge ${cls}\">${lbl}</span></div>`;}\nout.innerHTML=html;}\nevalAll();\n</script>\n</body>\n</html>\n");
}

static void emit_systemd(const Program *p, FILE *out) {
    fprintf(out, "# Generated by karac v1.1.1 — Linux GPIO / systemd unit\n");
    fprintf(out, "[Unit]\nDescription=Kara automation daemon (%d rules, %d sensors)\nAfter=network.target\n\n",
            p->rule_count, p->sensor_count);
    fprintf(out, "[Service]\nType=simple\nExecStart=/usr/local/bin/kara-app --loop 0 --json\nRestart=always\nRestartSec=2\n\n");
    fprintf(out, "[Install]\nWantedBy=multi-user.target\n");
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("karac v1.1.1 - Kara (.kr) -> C99 / Arduino / ESP32 / PLC compiler\n\n");
        printf("Usage:\n");
        printf("  karac doctor                           Check local toolchain (cc, git, arduino-cli)\n");
        printf("  karac init --template=<name>           Create starter (irigasi, greenhouse, plc-factory)\n");
        printf("  karac fmt [--check|--stdout] <file.kr> Format .kr source canonically\n");
        printf("  karac outline [--json] <file.kr>       Print compact declaration summary\n");
        printf("  karac check [--strict] [--json] <f.kr> Validate syntax, units & AI schemas\n");
        printf("  karac sim [--json] <file.kr>           Run hardware-in-the-loop simulation\n");
        printf("  karac graph <file.kr>                  Emit Mermaid flowchart topology\n");
        printf("  karac emit-c <file.kr>                 Emit standalone C99\n");
        printf("  karac emit-ino [--header] <file.kr>    Emit Arduino/ESP32 .ino or drop-in .h\n");
        printf("  karac emit-st <file.kr>                Emit IEC 61131-3 Structured Text (PLC)\n");
        printf("  karac emit-twin <file.kr>              Emit standalone 1-file HTML digital twin\n");
        printf("  karac emit-systemd <file.kr>           Emit Linux systemd service unit\n");
        printf("  karac build <file.kr> -o <out>         Compile .kr to native binary\n");
        return argc < 2 ? 1 : 0;
    }

    const char *cmd = argv[1];
    if (strcmp(cmd, "-v") == 0 || strcmp(cmd, "--version") == 0) {
        printf("karac 1.1.1\n");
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
    if (strcmp(cmd, "fmt") == 0) {
        bool check_only = false, to_stdout = false;
        const char *input = NULL;
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--check") == 0) check_only = true;
            else if (strcmp(argv[i], "--stdout") == 0) to_stdout = true;
            else if (!input) input = argv[i];
        }
        if (!input) { fprintf(stderr, "error: missing input .kr file\n"); return 1; }
        return run_fmt(input, check_only, to_stdout);
    }

    bool header_mode = false;
    bool strict_mode = false;
    const char *input = NULL;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--json") == 0) g_json_mode = true;
        else if (strcmp(argv[i], "--header") == 0) header_mode = true;
        else if (strcmp(argv[i], "--strict") == 0) strict_mode = true;
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) i++;
        else if (!input && argv[i][0] != '-') input = argv[i];
    }
    if (!input) {
        if (g_json_mode) emit_diag("K000", "", 0, "missing input .kr file");
        else fprintf(stderr, "error: missing input .kr file\n");
        return 1;
    }

    Program prog;
    memset(&prog, 0, sizeof(prog));
    if (parse_file(input, &prog) != 0) return 1;

    if (strict_mode) {
        for (int i = 0; i < prog.rule_count; i++) {
            if (!prog.rules[i].has_failsafe) {
                char msg[256];
                snprintf(msg, sizeof(msg), "rule '%s' is missing required 'failsafe' block (--strict)", prog.rules[i].name);
                emit_diag("K007", input, prog.rules[i].line_no, msg);
                return 1;
            }
        }
    }

    if (strcmp(cmd, "outline") == 0) {
        emit_outline(&prog, input, g_json_mode);
        return 0;
    } else if (strcmp(cmd, "check") == 0) {
        char warn_names[MAX_ITEMS * 2][MAX_NAME];
        char warn_kinds[MAX_ITEMS * 2][16];
        int warn_count = 0;
        for (int i = 0; i < prog.sensor_count; i++) {
            bool used = false;
            for (int r = 0; r < prog.rule_count; r++) {
                if (strcmp(prog.rules[r].sensor_name, prog.sensors[i].name) == 0 ||
                    strcmp(prog.rules[r].sensor2_name, prog.sensors[i].name) == 0) {
                    used = true;
                    break;
                }
            }
            if (!used && warn_count < MAX_ITEMS * 2) {
                strncpy(warn_names[warn_count], prog.sensors[i].name, MAX_NAME - 1);
                strncpy(warn_kinds[warn_count], "sensor", 15);
                warn_count++;
            }
        }
        for (int i = 0; i < prog.actuator_count; i++) {
            bool used = false;
            for (int r = 0; r < prog.rule_count; r++) {
                Rule *rl = &prog.rules[r];
                if (strcmp(rl->on_actuator, prog.actuators[i].name) == 0 ||
                    strcmp(rl->off_actuator, prog.actuators[i].name) == 0 ||
                    strcmp(rl->failsafe_actuator, prog.actuators[i].name) == 0) {
                    used = true;
                }
                for (int a = 0; a < rl->on_cnt; a++) if (strcmp(rl->on_acts[a], prog.actuators[i].name) == 0) used = true;
                for (int a = 0; a < rl->off_cnt; a++) if (strcmp(rl->off_acts[a], prog.actuators[i].name) == 0) used = true;
                for (int a = 0; a < rl->fs_cnt; a++) if (strcmp(rl->fs_acts[a], prog.actuators[i].name) == 0) used = true;
                if (used) break;
            }
            if (!used && warn_count < MAX_ITEMS * 2) {
                strncpy(warn_names[warn_count], prog.actuators[i].name, MAX_NAME - 1);
                strncpy(warn_kinds[warn_count], "actuator", 15);
                warn_count++;
            }
        }
        if (g_json_mode) {
            fputs("{\"ok\":true,\"file\":", stdout);
            write_json_str(stdout, input);
            fprintf(stdout, ",\"units\":%d,\"sensors\":%d,\"actuators\":%d,\"schemas\":%d,\"rules\":%d,\"diagnostics\":[],\"warnings\":[",
                    prog.unit_count, prog.sensor_count, prog.actuator_count, prog.schema_count, prog.rule_count);
            for (int w = 0; w < warn_count; w++) {
                char wmsg[256];
                snprintf(wmsg, sizeof(wmsg), "unused %s '%s'", warn_kinds[w], warn_names[w]);
                if (w > 0) fputc(',', stdout);
                fputs("{\"code\":\"K008\",\"severity\":\"warning\",\"message\":", stdout);
                write_json_str(stdout, wmsg);
                fputs(",\"hint\":", stdout);
                write_json_str(stdout, hint_for_code("K008"));
                fputc('}', stdout);
            }
            fputs("]}\n", stdout);
        } else {
            for (int w = 0; w < warn_count; w++) {
                fprintf(stderr, "warning[K008] %s: unused %s '%s'\n", input, warn_kinds[w], warn_names[w]);
            }
            printf("OK: %s (%d units, %d sensors, %d actuators, %d schemas, %d rules)\n",
                   input, prog.unit_count, prog.sensor_count, prog.actuator_count, prog.schema_count, prog.rule_count);
        }
        return 0;
    } else if (strcmp(cmd, "sim") == 0) {
        return run_sim(&prog, g_json_mode);
    } else if (strcmp(cmd, "graph") == 0) {
        emit_graph(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-c") == 0) {
        emit_c(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-ino") == 0) {
        if (header_mode) emit_ino_header(&prog, stdout);
        else emit_ino(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-st") == 0) {
        emit_st(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-twin") == 0) {
        emit_twin(&prog, stdout);
        return 0;
    } else if (strcmp(cmd, "emit-systemd") == 0) {
        emit_systemd(&prog, stdout);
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
