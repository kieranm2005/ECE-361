/*
 * sensor.h: ECE 361, Fall 2026, project 19 server room cooling
 *
 * reading_t and sensor_read, matching the HW6 artifact: a reading carries a
 * timestamp t, temp_c in C, and rh_pct in %RH, each rounded to 0.1.
 */
#ifndef SENSOR_H
#define SENSOR_H

#include <stdint.h>
#include <time.h>

typedef struct {
    time_t t;        /* timestamp of the reading, as a time_t */
    float  temp_c;   /* temperature in degrees C, rounded to 0.1 */
    float  rh_pct;   /* relative humidity in %RH, rounded to 0.1 */
} reading_t;

/*
 * sensor_read: reads TEMP_REG and HUMID_REG, converts with the AHT20
 * formulas, rounds to 0.1, stores the results with timestamp now in *r.
 * Returns 0 on success, or the iom361 return code on a failed read; on
 * failure *r is unchanged.
 */
int sensor_read(uint32_t *base, time_t now, reading_t *r);

#endif /* SENSOR_H */