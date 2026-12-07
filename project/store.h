/*
 * store.h: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Storage module: one record_t per tick, holding the reading, the state at
 * that moment, and the status word. Ordered by relative humidity quantized
 * to 1 %RH (key K4), so 45.2 and 45.7 share a key. Equal keys are common
 * and go right, mirroring hw08/bst.c. Opaque: only store.c knows what is
 * inside. Does not drive hardware and does not print.
 */
#ifndef STORE_H
#define STORE_H

#include <time.h>

#include "sensor.h"

#define STORE_MAX     4
#define STORE_RECORDS 4096

typedef struct {
    reading_t   reading;
    int         state;
    unsigned    status;
} record_t;

typedef struct store store_t;

int record_compare(const record_t *a, const record_t *b);

store_t *store_create(void);
void     store_destroy(store_t *st);
int      store_insert(store_t *st, const record_t *rec);
const record_t *store_find(const store_t *st, const record_t *probe);
int      store_walk(const store_t *st,
                    int (*visit)(const record_t *rec, void *ctx),
                    void *ctx);
int      store_count(const store_t *st);
int      store_height(const store_t *st);

#endif /* STORE_H */