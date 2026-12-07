/*
 * main.c: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Scenario replay. The scenario file is loaded into a fixed array (no
 * malloc), then for every tick from 0 to the scenario's last tick:
 *   1. the world is set with _iom361_set_sensor1 and _iom361_set_switches
 *   2. the clock is start + tick
 *   3. the sensor is read, and the switch register is read
 *   4. fsm_event_from builds the event; fsm_event_resolve promotes it to
 *      EV_CRITICAL_60 if the FSM has been in CRITICAL for 60 ticks
 *   5. fsm_step advances the state and updates the counter in ctx
 *   6. the LEDs and RGB LED are written from the new state
 *   7. one trace line is printed, in the project's trace format
 *   8. the record is stored and the reading is added to the aux buffer
 *
 * Trace format, field order: timestamp (UTC), state=<name>, temp=%.1f,
 * rh=%.1f, leds=0x%x, status=0x%08x.
 *
 * Scenario format (ASSIGNMENT.md):
 *   - # comments and blank lines are ignored
 *   - start <unix_timestamp>     required, once, before any data line
 *   - <tick> <temp> <rh> 0x<sw>  one or more lines, ticks strictly
 *                                increasing, first tick must be 0
 * Between lines the values hold. At most SCENARIO_MAX_LINES data lines.
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "iom361_r4.h"
#include "sensor.h"
#include "fsm.h"
#include "store.h"
#include "aux.h"
#include "report.h"

#define DEVICE_NAME         "serverroom"
#define N_SWITCHES          1
#define N_LEDS              3
#define SCENARIO_MAX_LINES  1000
#define LINE_BUF            256

/* ---------- scenario loader (folded in from HW6's scenario module) ---------- */

typedef struct {
    uint32_t tick;
    float    temp_c;
    float    rh_pct;
    uint32_t switches;
} scenario_line_t;

typedef struct {
    time_t          start;
    int             nlines;
    scenario_line_t lines[SCENARIO_MAX_LINES];
} scenario_t;

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return s;
}

static int parse_u32(const char *tok, uint32_t *out)
{
    errno = 0;
    char *end = NULL;
    unsigned long v = strtoul(tok, &end, 10);
    if (errno != 0 || end == tok || *end != '\0' || v > 0xFFFFFFFFul)
        return -1;
    *out = (uint32_t)v;
    return 0;
}

static int parse_float(const char *tok, float *out)
{
    errno = 0;
    char *end = NULL;
    float v = strtof(tok, &end);
    if (errno != 0 || end == tok || *end != '\0')
        return -1;
    *out = v;
    return 0;
}

static int parse_switches(const char *tok, uint32_t *out)
{
    if (tok[0] != '0' || (tok[1] != 'x' && tok[1] != 'X'))
        return -1;
    errno = 0;
    char *end = NULL;
    unsigned long v = strtoul(tok, &end, 16);
    if (errno != 0 || end == tok || *end != '\0' || v > 0xFFFFFFFFul)
        return -1;
    *out = (uint32_t)v;
    return 0;
}

/*
 * scenario_load: returns 0 on success, or the 1-based physical line number
 * of the first bad line (comments and blanks counted). Rejections:
 *   - cannot open the file                     -> returns 1
 *   - line longer than LINE_BUF
 *   - a data line before "start", or a second "start" line
 *   - a line with too few or too many fields
 *   - "switches" without a 0x prefix
 *   - an unparseable number
 *   - a tick that does not strictly increase
 *   - the first data line's tick is not 0
 *   - more than SCENARIO_MAX_LINES data lines
 */
static int scenario_load(const char *path, scenario_t *s)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return 1;

    s->start = 0;
    s->nlines = 0;

    char buf[LINE_BUF];
    int lineno = 0;
    int have_start = 0;

    while (fgets(buf, sizeof buf, fp) != NULL) {
        lineno++;

        if (strchr(buf, '\n') == NULL && !feof(fp)) {
            fclose(fp);
            return lineno;
        }

        char *line = trim(buf);
        if (*line == '\0' || *line == '#')
            continue;

        char *tok[5];
        int ntok = 0;
        for (char *p = strtok(line, " \t"); p != NULL; p = strtok(NULL, " \t")) {
            if (ntok == 5) { fclose(fp); return lineno; }
            tok[ntok++] = p;
        }

        if (strcmp(tok[0], "start") == 0) {
            if (have_start || ntok != 2) { fclose(fp); return lineno; }
            errno = 0;
            char *end = NULL;
            long long v = strtoll(tok[1], &end, 10);
            if (errno != 0 || end == tok[1] || *end != '\0') {
                fclose(fp);
                return lineno;
            }
            s->start = (time_t)v;
            have_start = 1;
            continue;
        }

        if (!have_start || ntok != 4) { fclose(fp); return lineno; }

        scenario_line_t ln;
        if (parse_u32(tok[0], &ln.tick) != 0
            || parse_float(tok[1], &ln.temp_c) != 0
            || parse_float(tok[2], &ln.rh_pct) != 0
            || parse_switches(tok[3], &ln.switches) != 0)
        {
            fclose(fp);
            return lineno;
        }

        if (s->nlines == 0 && ln.tick != 0) { fclose(fp); return lineno; }
        if (s->nlines > 0 && ln.tick <= s->lines[s->nlines - 1].tick) {
            fclose(fp);
            return lineno;
        }
        if (s->nlines >= SCENARIO_MAX_LINES) { fclose(fp); return lineno; }

        s->lines[s->nlines++] = ln;
    }

    fclose(fp);
    return 0;
}

/*
 * scenario_at: the line in force at tick (values hold between lines).
 * Returns 0 and fills *out on success, -1 if tick precedes the first line.
 */
static int scenario_at(const scenario_t *s, uint32_t tick, scenario_line_t *out)
{
    if (s->nlines == 0 || tick < s->lines[0].tick)
        return -1;

    int lo = 0;
    int hi = s->nlines - 1;
    int ans = 0;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (s->lines[mid].tick <= tick) {
            ans = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    *out = s->lines[ans];
    return 0;
}

static uint32_t scenario_last_tick(const scenario_t *s)
{
    return s->nlines ? s->lines[s->nlines - 1].tick : 0;
}

/* ---------- trace printing ---------- */

static void print_time(time_t t)
{
    struct tm *tm_utc = gmtime(&t);
    char buf[32];

    if (tm_utc == NULL
        || strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", tm_utc) == 0)
    {
        fputs("<invalid time>", stdout);
        return;
    }
    fputs(buf, stdout);
}

/* ---------- main ---------- */

int main(int argc, char **argv)
{
    int want_report = 0;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s scenario.txt [--report]\n", argv[0]);
        return 2;
    }
    if (argc == 3) {
        if (strcmp(argv[2], "--report") != 0) {
            fprintf(stderr, "%s: unknown option %s\n", argv[0], argv[2]);
            return 2;
        }
        want_report = 1;
    }

    scenario_t sc;
    int line = scenario_load(argv[1], &sc);
    if (line != 0) {
        fprintf(stderr, "%s: line %d: bad scenario line\n", argv[1], line);
        return 1;
    }
    if (sc.nlines == 0) {
        fprintf(stderr, "%s: no scenario lines\n", argv[1]);
        return 1;
    }

    int rc;
    uint32_t *base = iom361_initialize(N_SWITCHES, N_LEDS, &rc);
    if (base == NULL) {
        fprintf(stderr, "%s: iom361_initialize failed: %d\n", DEVICE_NAME, rc);
        return 1;
    }
    iom361_set_display(false);

    store_t *store = store_create();
    if (store == NULL) {
        fprintf(stderr, "%s: store_create failed\n", DEVICE_NAME);
        return 1;
    }
    aux_t *buf = aux_create();
    if (buf == NULL) {
        fprintf(stderr, "%s: aux_create failed\n", DEVICE_NAME);
        store_destroy(store);
        return 1;
    }

    fsm_state_t state = STATE_NORMAL;
    fsm_ctx_t   ctx   = { 0 };
    uint32_t    before_sw = 0;
    uint32_t    last_tick = scenario_last_tick(&sc);

    for (uint32_t tick = 0; tick <= last_tick; tick++) {
        scenario_line_t ln;
        if (scenario_at(&sc, tick, &ln) != 0) {
            fprintf(stderr, "internal error: no line for tick %u\n", tick);
            aux_destroy(buf);
            store_destroy(store);
            return 1;
        }

        _iom361_set_sensor1(ln.temp_c, ln.rh_pct);
        _iom361_set_switches(ln.switches);

        time_t now = sc.start + (time_t)tick;

        reading_t r;
        if (sensor_read(base, now, &r) != 0) {
            fprintf(stderr, "sensor_read failed at tick %u\n", tick);
            aux_destroy(buf);
            store_destroy(store);
            return 1;
        }

        uint32_t now_sw = iom361_readReg(base, SWITCHES_REG, &rc);
        if (rc != 0) {
            fprintf(stderr, "switch read failed at tick %u\n", tick);
            aux_destroy(buf);
            store_destroy(store);
            return 1;
        }

        fsm_event_t ev = fsm_event_from(&r, now_sw, before_sw);
        ev = fsm_event_resolve(&ctx, state, ev);

        fsm_action_t act = A_NONE;
        state = fsm_step(&ctx, state, ev, &act);

        uint32_t leds = fsm_leds_for_state(state);
        (void) iom361_writeReg(base, LEDS_REG, leds, &rc);
        if (rc != 0) {
            fprintf(stderr, "LED write failed at tick %u\n", tick);
            aux_destroy(buf);
            store_destroy(store);
            return 1;
        }
        (void) iom361_writeReg(base, RGB_LED_REG, fsm_rgb_for_state(state), NULL);

        uint32_t status = fsm_status_pack(state);

        record_t rec;
        rec.reading = r;
        rec.state   = (int) state;
        rec.status  = status;
        (void) store_insert(store, &rec);
        (void) aux_add(buf, &r);

        if (!want_report) {
            print_time(now);
            printf(" state=%s temp=%.1f rh=%.1f leds=0x%x status=0x%08x\n",
                   fsm_state_name(state),
                   (double) r.temp_c, (double) r.rh_pct,
                   (unsigned) leds, (unsigned) status);
        }

        before_sw = now_sw;
    }

    if (want_report)
        report_print(store, stdout);

    aux_destroy(buf);
    store_destroy(store);
    return 0;
}