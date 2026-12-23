#include <ctype.h>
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
} Sensor;

typedef struct {
    char name[MAX_NAME];
    char kind[MAX_NAME];
    char spec[128];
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

static bool has_actuator(const Program *p, const char *name) {
    for (int i = 0; i < p->actuator_count; i++) {
        if (strcmp(p->actuators[i].name, name) == 0) return true;
    }
    return false;
}

static bool has_schema(const Program *p, const char *name) {
    for (int i = 0; i < p->schema_count; i++) {
        if (strcmp(p->schemas[i].name, name) == 0) return true;
    }
    return false;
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
                if (!has_actuator(p, aname)) {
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
                if (!has_actuator(p, aname)) {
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
    fprintf(out, "/* Generated by karac v0.2 (Kara -> C99) */\n");
    fprintf(out, "#include <stdio.h>\n#include <stdbool.h>\n#include <stdlib.h>\n#include <string.h>\n\n");

    for (int i = 0; i < p->sensor_count; i++) {
        fprintf(out, "/* sensor %s: %s @ %s */\n",
                p->sensors[i].name, p->sensors[i].unit, p->sensors[i].spec);
    }

    fprintf(out, "\nint main(int argc, char **argv) {\n");
    fprintf(out, "    double mock_val = 28.0;\n");
    fprintf(out, "    double confidence = 0.92;\n");
    fprintf(out, "    bool sensor_ok = true;\n");
    fprintf(out, "    bool json_mode = false;\n");
    fprintf(out, "    bool csv_mode = false;\n");
    fprintf(out, "    int pos = 0;\n");
    fprintf(out, "    for (int i = 1; i < argc; i++) {\n");
    fprintf(out, "        if (strcmp(argv[i], \"--json\") == 0) json_mode = true;\n");
    fprintf(out, "        else if (strcmp(argv[i], \"--csv\") == 0) csv_mode = true;\n");
    fprintf(out, "        else if (argv[i][0] == 'e' || argv[i][0] == 'E') sensor_ok = false;\n");
    fprintf(out, "        else if (pos == 0) { mock_val = atof(argv[i]); pos++; }\n");
    fprintf(out, "        else if (pos == 1) { confidence = atof(argv[i]); pos++; }\n");
    fprintf(out, "    }\n\n");

    for (int i = 0; i < p->rule_count; i++) {
        const Rule *r = &p->rules[i];
        const char *fs_act = r->failsafe_actuator[0] ? r->failsafe_actuator : r->off_actuator;
        fprintf(out, "    const char *action = \"noop\";\n");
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
        fprintf(out, "    if (json_mode) printf(\"{\\\"rule\\\":\\\"%s\\\",\\\"sensor\\\":\\\"%s\\\",\\\"value\\\":%%.1f,\\\"unit\\\":\\\"%s\\\",\\\"confidence\\\":%%.2f,\\\"status\\\":\\\"ok\\\",\\\"action\\\":\\\"%%s\\\"}\\n\", mock_val, confidence, action);\n", r->name, r->sensor_name, r->threshold_unit);
        fprintf(out, "    else if (csv_mode) printf(\"%s,%s,%%.1f,%%.2f,ok,%%s\\n\", mock_val, confidence, action);\n", r->name, r->sensor_name);
        fprintf(out, "    else {\n");
        fprintf(out, "        printf(\"[rule:%s every %s]\\n\", \"%s\", \"%s\");\n", "%s", "%s", r->name, r->interval);
        fprintf(out, "        printf(\"  sensor %s = %%.1f %s\\n\", mock_val);\n", r->sensor_name, r->threshold_unit);
        fprintf(out, "        printf(\"  ACTION   -> %%s\\n\", action);\n");
        fprintf(out, "    }\n");
    }

    fprintf(out, "    return 0;\n}\n");
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("karac v0.2 - Kara (.kr) -> C99 compiler\n\n");
        printf("Usage:\n");
        printf("  karac check <file.kr>              Validate syntax, units & AI schemas\n");
        printf("  karac emit-c <file.kr>             Emit generated C99 to stdout\n");
        printf("  karac build <file.kr> -o <out>     Compile .kr to native binary\n");
        return argc < 2 ? 1 : 0;
    }

    const char *cmd = argv[1];
    if (strcmp(cmd, "-v") == 0 || strcmp(cmd, "--version") == 0) {
        printf("karac 0.2.0\n");
        return 0;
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
    } else if (strcmp(cmd, "emit-c") == 0) {
        emit_c(&prog, stdout);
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
        snprintf(sh_cmd, sizeof(sh_cmd), "cc -O2 %s -o %s", tmp_c, out_bin);
        int rc = system(sh_cmd);
        remove(tmp_c);
        if (rc != 0) return 1;
        printf("Built native: %s\n", out_bin);
        return 0;
    }

    fprintf(stderr, "error: unknown command '%s'\n", cmd);
    return 1;
}
