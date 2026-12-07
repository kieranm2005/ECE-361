/*
 * report.c: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Q6 report: first and last reading strictly outside 20..80 %RH, and how
 * many such readings there were. Reads the store via store_walk.
 */
#include <time.h>

#include "report.h"

typedef struct {
    report_summary_t sum;
} walk_ctx_t;

static int visit(const record_t *rec, void *ctx)
{
    walk_ctx_t *w = ctx;

    if (rec->reading.rh_pct < 20.0f || rec->reading.rh_pct > 80.0f) {
        if (w->sum.first_tick == (time_t) -1)
            w->sum.first_tick = rec->reading.t;
        w->sum.last_tick = rec->reading.t;
        w->sum.count++;
    }
    return 0;
}

report_summary_t report_first_last(const store_t *st)
{
    walk_ctx_t w;

    w.sum.first_tick = (time_t) -1;
    w.sum.last_tick  = (time_t) -1;
    w.sum.count      = 0;

    if (st != NULL)
        (void) store_walk(st, visit, &w);
    return w.sum;
}

static void print_time_to(FILE *out, time_t t)
{
    struct tm *tm_utc = gmtime(&t);
    char buf[32];

    if (tm_utc == NULL
        || strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", tm_utc) == 0)
    {
        fputs("<invalid time>", out);
        return;
    }
    fputs(buf, out);
}

void report_print(const store_t *st, FILE *out)
{
    report_summary_t sum;

    if (out == NULL)
        return;

    sum = report_first_last(st);

    if (sum.count == 0) {
        fprintf(out, "out-of-band humidity: never\n");
        return;
    }

    fprintf(out, "out-of-band humidity: %d readings\n", sum.count);
    fputs("first: ", out);
    print_time_to(out, sum.first_tick);
    fputc('\n', out);
    fputs("last:  ", out);
    print_time_to(out, sum.last_tick);
    fputc('\n', out);
}