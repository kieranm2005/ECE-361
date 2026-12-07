/*
 * store.c: ECE 361, Fall 2026, project 19 server room cooling
 *
 * BST of record_t, keyed by K4: relative humidity quantized to 1 %RH.
 * Mirrors hw08/bst.c: smaller keys go left, all others (including equal
 * keys) go right. record_compare compares only the key; the tree's
 * >= 0 branch puts an equal key to the right, so in-order gives equal-key
 * records in insertion (= tick) order.
 *
 * store_find returns the leftmost match: walk left while the comparison
 * is <= 0, remembering the most recent match; go right otherwise. For
 * equal-goes-right, the leftmost match is the earliest-tick record with
 * that RH key.
 */
#include <stdlib.h>

#include "store.h"

struct node {
    record_t     rec;
    struct node *left;
    struct node *right;
};

struct store {
    struct node *root;
    size_t       size;
};

/* Quantize RH to a 1 %RH key, truncating toward zero. 45.2 and 45.7 both
 * give 45; 45.9 and 46.0 give 45 and 46 respectively. */
static int rh_key(float rh)
{
    return (int) rh;
}

int record_compare(const record_t *a, const record_t *b)
{
    int ka;
    int kb;

    if (a == NULL || b == NULL) {
        if (a == b)
            return 0;
        return (a == NULL) ? -1 : 1;
    }

    ka = rh_key(a->reading.rh_pct);
    kb = rh_key(b->reading.rh_pct);
    if (ka < kb)
        return -1;
    if (ka > kb)
        return 1;
    return 0;
}

store_t *store_create(void)
{
    store_t *st = malloc(sizeof *st);

    if (st == NULL)
        return NULL;
    st->root = NULL;
    st->size = 0;
    return st;
}

static void free_subtree(struct node *n)
{
    if (n == NULL)
        return;
    free_subtree(n->left);
    free_subtree(n->right);
    free(n);
}

void store_destroy(store_t *st)
{
    if (st == NULL)
        return;
    free_subtree(st->root);
    free(st);
}

int store_insert(store_t *st, const record_t *rec)
{
    struct node *new_node;

    if (st == NULL || rec == NULL)
        return -1;

    new_node = malloc(sizeof *new_node);
    if (new_node == NULL)
        return -1;
    new_node->rec   = *rec;
    new_node->left  = NULL;
    new_node->right = NULL;

    if (st->root == NULL) {
        st->root = new_node;
        st->size++;
        return 0;
    }

    struct node *current = st->root;
    for (;;) {
        if (record_compare(rec, &current->rec) < 0) {
            if (current->left == NULL) {
                current->left = new_node;
                st->size++;
                return 0;
            }
            current = current->left;
        } else {
            if (current->right == NULL) {
                current->right = new_node;
                st->size++;
                return 0;
            }
            current = current->right;
        }
    }
}

const record_t *store_find(const store_t *st, const record_t *probe)
{
    struct node *current;
    const record_t *found = NULL;

    if (st == NULL || probe == NULL)
        return NULL;

    current = st->root;
    while (current != NULL) {
        int cmp = record_compare(probe, &current->rec);
        if (cmp < 0) {
            current = current->left;
        } else if (cmp > 0) {
            current = current->right;
        } else {
            found = &current->rec;
            current = current->left;
        }
    }
    return found;
}

static int walk_subtree(const struct node *n,
                        int (*visit)(const record_t *rec, void *ctx),
                        void *ctx)
{
    int rc;

    if (n == NULL)
        return 0;

    rc = walk_subtree(n->left, visit, ctx);
    if (rc != 0)
        return rc;

    rc = visit(&n->rec, ctx);
    if (rc != 0)
        return rc;

    return walk_subtree(n->right, visit, ctx);
}

int store_walk(const store_t *st,
               int (*visit)(const record_t *rec, void *ctx),
               void *ctx)
{
    if (st == NULL || visit == NULL)
        return -1;
    return walk_subtree(st->root, visit, ctx);
}

int store_count(const store_t *st)
{
    return st ? (int) st->size : 0;
}

static size_t subtree_height(const struct node *n)
{
    if (n == NULL)
        return 0;

    size_t l = subtree_height(n->left);
    size_t r = subtree_height(n->right);
    return 1 + (l > r ? l : r);
}

int store_height(const store_t *st)
{
    if (st == NULL)
        return 0;
    return (int) subtree_height(st->root);
}