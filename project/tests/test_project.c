/*
 * test_project.c: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Aggregate unit tests for sensor.c, store.c, aux.c, report.c, fsm.c,
 * and the status word. PASS or FAIL per check, one summary line, nonzero
 * exit status if anything fails.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "iom361_r4.h"
#include "sensor.h"
#include "store.h"
#include "aux.h"
#include "report.h"
#include "fsm.h"
#include "bits.h"

static int passed = 0;
static int failed = 0;

static void check(int ok, const char *what)
{
    printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (ok) passed++; else failed++;
}

static int near(double a, double b, double eps) { return fabs(a - b) < eps; }

static reading_t mk(time_t t, float temp, float rh)
{
    reading_t r; r.t = t; r.temp_c = temp; r.rh_pct = rh; return r;
}

static record_t mkrec(time_t t, float temp, float rh, int state)
{
    record_t r;
    r.reading = mk(t, temp, rh);
    r.state = state;
    r.status = 0;
    return r;
}

/* ---- record_compare ---- */
static void test_record_compare(void)
{
    record_t a = mkrec(100, 22.0f, 45.2f, 0);
    record_t b = mkrec(200, 22.0f, 45.7f, 0);
    record_t c = mkrec(300, 22.0f, 46.1f, 0);
    record_t d = mkrec(400, 22.0f, 45.9f, 0);
    record_t e = mkrec(500, 22.0f, 46.0f, 0);

    check(record_compare(&a, &b) == 0, "record_compare: 45.2 and 45.7 same step");
    check(record_compare(&a, &d) == 0, "record_compare: 45.2 and 45.9 same step");
    check(record_compare(&a, &c) <  0, "record_compare: 45.x before 46.x");
    check(record_compare(&c, &a) >  0, "record_compare: 46.x after 45.x");
    check(record_compare(&a, &e) <  0, "record_compare: 45.9 before 46.0 boundary");
    check(record_compare(&e, &e) == 0, "record_compare: same record equal");
    check(record_compare(NULL, NULL) == 0, "record_compare: NULL == NULL");
}

/* ---- clock ---- */
static void test_clock(void)
{
    time_t start = (time_t) 1791273600;
    struct tm *tm;
    char buf[32];

    tm = gmtime(&start);
    check(tm != NULL && strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", tm) > 0
          && strcmp(buf, "2026-10-06 08:00:00") == 0,
          "clock: start prints as given");

    time_t t59 = start + 59;
    tm = gmtime(&t59);
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", tm);
    check(strcmp(buf, "2026-10-06 08:00:59") == 0, "clock: start + 59");

    time_t before_midnight = (time_t) 1791331199;
    time_t after = before_midnight + 1;
    tm = gmtime(&after);
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", tm);
    check(strcmp(buf, "2026-10-07 00:00:00") == 0, "clock: 23:59:59 -> 00:00:00 next day");

    time_t feb28 = (time_t) 1803859199;
    time_t mar1 = feb28 + 1;
    tm = gmtime(&mar1);
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", tm);
    check(strcmp(buf, "2027-03-01 00:00:00") == 0, "clock: 28 Feb 2027 -> 1 Mar 2027");
}

/* ---- store ---- */
static void test_store(void)
{
    store_t *st;

    st = store_create();
    check(st != NULL, "store: create");
    check(store_count(st) == 0, "store: empty count 0");
    check(store_height(st) == 0, "store: empty height 0");

    record_t r1 = mkrec(1000, 22.0f, 45.2f, 0);
    check(store_insert(st, &r1) == 0, "store: insert into empty");
    check(store_count(st) == 1, "store: count 1 after one insert");
    check(store_height(st) == 1, "store: height 1 for one node");

    record_t r2 = mkrec(2000, 22.0f, 45.7f, 1);
    record_t r3 = mkrec(3000, 22.0f, 45.9f, 2);
    store_insert(st, &r2);
    store_insert(st, &r3);
    check(store_count(st) == 3, "store: duplicates kept");

    const record_t *f = store_find(st, &r2);
    check(f != NULL, "store: find duplicate");
    check(f != NULL && f->reading.t == 1000,
          "store: find returns leftmost (earliest tick) match");

    record_t missing = mkrec(0, 22.0f, 99.0f, 0);
    check(store_find(st, &missing) == NULL, "store: find missing returns NULL");
    check(store_find(st, NULL) == NULL, "store: find NULL probe");

    store_t *big = store_create();
    int i;
    for (i = 0; i < 100; i++) {
        record_t rr = mkrec((time_t)(i * 10), 22.0f, (float)(i % 100), 0);
        store_insert(big, &rr);
    }
    check(store_count(big) == 100, "store: 100 inserts");

    store_destroy(st);
    store_destroy(big);
    store_destroy(NULL);
    check(1, "store: destroy NULL and non-NULL do not crash");
}

/* ---- aux ---- */
static void test_aux(void)
{
    aux_t *a;
    reading_t r;

    a = aux_create();
    check(a != NULL, "aux: create");
    check(aux_count(a) == 0, "aux: empty count 0");
    check(aux_is_full(a) == 0, "aux: empty not full");
    check(aux_get(a, 0, &r) == -1, "aux: get on empty fails");

    int i;
    for (i = 0; i < AUX_CAPACITY; i++) {
        reading_t rr = mk((time_t)i, 20.0f, (float)i);
        check(aux_add(a, &rr) == 0, "aux: add");
        if (i == 0) check(aux_count(a) == 1, "aux: count after first add");
    }
    check(aux_is_full(a) == 1, "aux: full after AUX_CAPACITY adds");
    check(aux_count(a) == AUX_CAPACITY, "aux: count == capacity");

    reading_t got;
    check(aux_get(a, 0, &got) == 0 && got.t == (time_t)(AUX_CAPACITY - 1),
          "aux: index 0 is newest");
    check(aux_get(a, AUX_CAPACITY - 1, &got) == 0 && got.t == 0,
          "aux: index count-1 is oldest");

    reading_t sentinel = mk((time_t) 9999, 0.0f, 0.0f);
    aux_add(a, &sentinel);
    check(aux_get(a, 0, &got) == 0 && got.t == (time_t) 9999,
          "aux: after wrap, newest is sentinel");
    check(aux_get(a, AUX_CAPACITY - 1, &got) == 0 && got.t == (time_t) 1,
          "aux: after wrap, oldest is the one that was second-oldest");

    aux_destroy(a);
    aux_destroy(NULL);
    check(1, "aux: destroy NULL and non-NULL do not crash");
}

/* ---- report ---- */
static void test_report(void)
{
    store_t *st;

    st = store_create();
    report_summary_t s = report_first_last(st);
    check(s.count == 0 && s.first_tick == (time_t)-1 && s.last_tick == (time_t)-1,
          "report: never -> zero and -1 sentinels");

    record_t r1 = mkrec(100, 22.0f, 15.0f, 0);
    record_t r2 = mkrec(200, 22.0f, 50.0f, 0);
    store_insert(st, &r1);
    store_insert(st, &r2);
    s = report_first_last(st);
    check(s.count == 1 && s.first_tick == 100 && s.last_tick == 100,
          "report: once -> first == last == t");

    record_t r3 = mkrec(300, 22.0f, 85.0f, 0);
    store_insert(st, &r3);
    s = report_first_last(st);
    check(s.count == 2 && s.first_tick == 100 && s.last_tick == 300,
          "report: first and last at ends of run");

    store_t *b = store_create();
    record_t b1 = mkrec(10, 22.0f, 20.0f, 0);
    record_t b2 = mkrec(20, 22.0f, 80.0f, 0);
    store_insert(b, &b1);
    store_insert(b, &b2);
    s = report_first_last(b);
    check(s.count == 0, "report: 20.0 and 80.0 are in band");
    store_destroy(b);

    store_destroy(st);
}

/* ---- status word ---- */
static void test_status(void)
{
    fsm_state_t states[] = { STATE_NORMAL, STATE_ELEVATED,
                             STATE_CRITICAL, STATE_FAILOVER };
    int i;
    for (i = 0; i < 4; i++) {
        uint32_t w = fsm_status_pack(states[i]);
        check(get_field(w, 0, 2) == (uint32_t) states[i],
              "status: state round-trips");
        check(get_field(w, 31, 2) == 0, "status: unused bits zero");
    }
    uint32_t wn = fsm_status_pack(STATE_NORMAL);
    uint32_t we = fsm_status_pack(STATE_ELEVATED);
    uint32_t wc = fsm_status_pack(STATE_CRITICAL);
    uint32_t wf = fsm_status_pack(STATE_FAILOVER);
    check(get_field(wn, 2, 1) == 0 && get_field(we, 2, 1) == 1,
          "status: WARN only in ELEVATED");
    check(get_field(wc, 3, 1) == 1 && get_field(wf, 3, 1) == 1,
          "status: ALARM in CRITICAL and FAILOVER");
    check(get_field(wf, 4, 1) == 1 && get_field(wf, 5, 1) == 1,
          "status: FAILOVER sets BACKUP_REQUEST and unacked");
}

/* ---- sensor thresholds ---- */
static void test_sensor(void)
{
    int rc;
    uint32_t *base = iom361_initialize(1, 3, &rc);
    reading_t r;

    if (base == NULL) { check(0, "sensor: initialize"); return; }
    iom361_set_display(false);

    _iom361_set_sensor1(0.0f, 50.0f);
    check(sensor_read(base, (time_t) 1, &r) == 0 && near(r.temp_c, 0.0, 1e-3),
          "sensor: 0 C reads back as 0.0");

    _iom361_set_sensor1(100.0f, 50.0f);
    check(sensor_read(base, (time_t) 2, &r) == 0 && near(r.temp_c, 100.0, 1e-3),
          "sensor: 100 C reads back as 100.0");

    _iom361_set_sensor1(27.0f, 50.0f);
    check(sensor_read(base, (time_t) 3, &r) == 0 && near(r.temp_c, 27.0, 1e-3),
          "sensor: 27.0 threshold reads back as 27.0");

    _iom361_set_sensor1(32.0f, 50.0f);
    check(sensor_read(base, (time_t) 4, &r) == 0 && near(r.temp_c, 32.0, 1e-3),
          "sensor: 32.0 threshold reads back as 32.0");
}

int main(void)
{
    printf("ECE 361 project 19 aggregate unit tests\n\n");

    test_record_compare();
    test_clock();
    test_store();
    test_aux();
    test_report();
    test_status();
    test_sensor();

    printf("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}