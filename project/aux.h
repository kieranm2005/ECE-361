/*
 * aux.h: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Circular buffer of the last N = 60 readings (second structure S3). When
 * full, a new reading overwrites the oldest. Index 0 is the newest reading,
 * index count-1 the oldest. Opaque, malloc-backed, same create/destroy
 * pattern as hw07/istack.
 */
#ifndef AUX_H
#define AUX_H

#include "sensor.h"

#define AUX_CAPACITY 60

typedef struct aux aux_t;

aux_t *aux_create(void);
void   aux_destroy(aux_t *a);
int    aux_add(aux_t *a, const reading_t *r);
int    aux_get(const aux_t *a, int i, reading_t *out);
int    aux_count(const aux_t *a);
int    aux_is_full(const aux_t *a);

#endif /* AUX_H */