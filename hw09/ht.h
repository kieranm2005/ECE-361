#ifndef HT_H
#define HT_H

#include <stddef.h>

/*
 * Opaque hash-table type. Keys are non-negative integers. The table
 * counts how many times each key has been added, using separate
 * chaining (each bucket is a singly linked list of key/count nodes).
 */
typedef struct ht ht_t;

/*
 * ht_create:
 *   Takes: number of buckets to allocate (nbuckets).
 *   Returns: a new, empty table whose nbuckets buckets are all empty;
 *            NULL if nbuckets is 0 or if memory runs out (in which case
 *            nothing is leaked).
 *   Assumes: nbuckets is a reasonable size; 0 is rejected.
 */
ht_t *ht_create(size_t nbuckets);

/*
 * ht_destroy:
 *   Takes: a table (may be NULL).
 *   Returns: nothing.
 *   Frees every node, the bucket array, and the table itself.
 *   Assumes: t is either NULL (does nothing) or a valid table pointer.
 */
void ht_destroy(ht_t *t);

/*
 * ht_add:
 *   Takes: a table t and a non-negative key.
 *   Returns: 0 on success; -1 if t is NULL or memory runs out, in which
 *            case the table is left unchanged.
 *   Counts one more occurrence of key. The key belongs to bucket
 *   key % nbuckets. If the key is already in that chain its count is
 *   incremented; otherwise a new node with count 1 is inserted at the
 *   front of the chain.
 *   Assumes: key >= 0.
 */
int ht_add(ht_t *t, int key);

/*
 * ht_count:
 *   Takes: a table t and a key.
 *   Returns: how many times key was added (0 if never added or if t is
 *            NULL).
 *   Assumes: key is a non-negative integer.
 */
size_t ht_count(const ht_t *t, int key);

/*
 * ht_size:
 *   Takes: a table t.
 *   Returns: the number of distinct keys stored (0 for NULL).
 *   Assumes: t is NULL or a valid table.
 */
size_t ht_size(const ht_t *t);

/*
 * ht_longest_chain:
 *   Takes: a table t.
 *   Returns: the number of nodes in the longest bucket chain (0 for an
 *            empty table or NULL).
 *   Assumes: t is NULL or a valid table.
 */
size_t ht_longest_chain(const ht_t *t);

#endif /* HT_H */