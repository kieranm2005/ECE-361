#include "ht.h"
#include <stdlib.h>

/* 
 * A node stores a key and its count. 
 * Used both as a dummy head for each bucket and for the actual data nodes.
 */
struct node {
    int key;            // Unused for dummy heads
    size_t count;       // Unused for dummy heads
    struct node *next;  // Points to the first real element, or NULL
};

struct ht {
    struct node *buckets; // Array of dummy head nodes
    size_t nbuckets;
    size_t size;
};

ht_t *ht_create(size_t nbuckets)
{
    if (nbuckets == 0) { // Reject 0 buckets
        return NULL;
    }

    ht_t *t = malloc(sizeof *t); // Allocate the table struct
    if (t == NULL) { // Check for allocation failure
        return NULL;
    }

    /*
     * Karumanchi allocates an array of pointers (struct HashTableNode **),
     * then immediately dereferences them (h->Table[i]->next = NULL) without
     * ever allocating the actual structs. I think this is a segfault flaw.
     * 
     * I allocated the dummy head nodes themselves contiguously in a 
     * single array using calloc (so they are zero-initialized).
     */
    t->buckets = calloc(nbuckets, sizeof *t->buckets); // Allocate an array of dummy head nodes
    if (t->buckets == NULL) {
        free(t); // Free the table struct if bucket allocation fails
        return NULL;
    }

    t->nbuckets = nbuckets; // Set the number of buckets
    t->size = 0; // Initialize the size to 0
    return t;
}

void ht_destroy(ht_t *t)
{
    if (t == NULL) {
        return;
    }
    // Free all nodes in each chain
    for (size_t i = 0; i < t->nbuckets; i++) {
        // Start at the node AFTER the dummy head
        struct node *n = t->buckets[i].next;
        while (n != NULL) { // Free the real nodes
            struct node *next = n->next; // Save the next node
            free(n); // Free the current node
            n = next; // Move to the next node
        }
    }

    free(t->buckets); // Free the array of dummy heads
    free(t); // Free the table struct itself
}

int ht_add(ht_t *t, int key)
{
    if (t == NULL) {
        return -1;
    }

    size_t idx = (size_t)key % t->nbuckets; // Determine the bucket index for the key
    
    // Search the chain, skipping the dummy head
    for (struct node *n = t->buckets[idx].next; n != NULL; n = n->next) { // Iterate through the real nodes in the chain
        if (n->key == key) { // Key found: increment its count
            n->count++;
            return 0;
        }
    }

    // Key not found: allocate a new real node
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
        return -1;
    }

    n->key = key; // Set the key for the new node
    n->count = 1; // Initialize the count to 1
    
    // Insert at the front of the real chain (immediately after dummy head)
    n->next = t->buckets[idx].next; // Link the new node to the current first real node (or NULL if the chain is empty)
    t->buckets[idx].next = n; // Link the dummy head to the new node
    
    t->size++; // Increment the count of distinct keys in the table
    return 0;
}

size_t ht_count(const ht_t *t, int key)
{
    if (t == NULL) {
        return 0;
    }

    size_t idx = (size_t)key % t->nbuckets; // Determine the bucket index for the key
    
    // Search the chain, skipping the dummy head
    for (const struct node *n = t->buckets[idx].next; n != NULL; n = n->next) {
        if (n->key == key) {
            return n->count;
        }
    }
    return 0; // Key not found: return 0
}

size_t ht_size(const ht_t *t)
{
    if (t == NULL) {
        return 0; // Return 0 for NULL table
    }
    return t->size; // Return the number of distinct keys stored in the table
}

size_t ht_longest_chain(const ht_t *t)
{
    if (t == NULL) {
        return 0; // Return 0 for NULL table
    }

    size_t longest = 0;
    for (size_t i = 0; i < t->nbuckets; i++) { // Iterate through each bucket
        size_t len = 0; // Initialize the length of the current chain
        // Count only real nodes, skipping the dummy head
        for (const struct node *n = t->buckets[i].next; n != NULL; n = n->next) {
            len++; // Increment the length for each real node in the chain
        }
        if (len > longest) {
            longest = len; // Update the longest chain length if the current chain is longer
        }
    }
    return longest; // Return the length of the longest chain found
}