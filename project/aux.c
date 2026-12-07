/*
 * aux.c: ECE 361, Fall 2026, project 19 server room cooling
 *
 * Circular buffer of the last AUX_CAPACITY readings. malloc-backed, same
 * create/destroy pattern as hw07/istack. head is the index of the newest
 * reading (after at least one add); count is 0..AUX_CAPACITY. aux_get(i)
 * maps i to (head - i + AUX_CAPACITY) % AUX_CAPACITY.
 */
#include <stdlib.h>

#include "aux.h"

struct aux {
    reading_t data[AUX_CAPACITY];
    int       head;
    int       count;
};

aux_t *aux_create(void)
{
    aux_t *a = malloc(sizeof *a);

    if (a == NULL)
        return NULL;

    a->head  = 0;
    a->count = 0;
    return a;
}

void aux_destroy(aux_t *a)
{
    if (a == NULL)
        return;
    free(a);
}

int aux_add(aux_t *a, const reading_t *r)
{
    if (a == NULL || r == NULL)
        return -1;

    if (a->count < AUX_CAPACITY) {
        a->head = (a->head + 1) % AUX_CAPACITY;
        a->count++;
    } else {
        a->head = (a->head + 1) % AUX_CAPACITY;
    }

    a->data[a->head] = *r;
    return 0;
}

int aux_get(const aux_t *a, int i, reading_t *out)
{
    int idx;

    if (a == NULL || out == NULL)
        return -1;
    if (i < 0 || i >= a->count)
        return -1;

    idx = a->head - i;
    if (idx < 0)
        idx += AUX_CAPACITY;
    *out = a->data[idx];
    return 0;
}

int aux_count(const aux_t *a)
{
    return a ? a->count : 0;
}

int aux_is_full(const aux_t *a)
{
    return a ? (a->count == AUX_CAPACITY) : 0;
}