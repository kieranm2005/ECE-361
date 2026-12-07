/*
 * report.h: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Q6 report: first and last reading whose relative humidity was strictly
 * outside 20..80 %RH, and the total number of such readings. If the
 * condition never held, first_tick and last_tick are (time_t)-1, count is
 * 0, and report_print says so. Reads the store through store.h only.
 */
#ifndef REPORT_H
#define REPORT_H

#include <stdio.h>
#include <time.h>

#include "store.h"

typedef struct {
    time_t first_tick;
    time_t last_tick;
    int    count;
} report_summary_t;

report_summary_t report_first_last(const store_t *st);
void             report_print(const store_t *st, FILE *out);

#endif /* REPORT_H */