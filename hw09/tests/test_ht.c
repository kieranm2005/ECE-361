#include "../ht.h"

#include <stdio.h>
#include <stdlib.h>

static int failures = 0;

#define CHECK(cond, msg)                                              \
    do {                                                              \
        if (cond) {                                                   \
            printf("PASS: %s\n", msg);                                \
        } else {                                                      \
            printf("FAIL: %s\n", msg);                                \
            failures++;                                               \
        }                                                             \
    } while (0)

int main(void)
{
    /* Reject a hash table with zero buckets. */
    CHECK(ht_create(0) == NULL, "ht_create(0) returns NULL");

    /* Verify a newly created table starts empty. */
    {
        ht_t *t = ht_create(10);
        CHECK(t != NULL, "ht_create(10) succeeds");
        CHECK(ht_size(t) == 0, "empty table has size 0");
        CHECK(ht_longest_chain(t) == 0, "empty table has longest chain 0");
        CHECK(ht_count(t, 42) == 0, "empty table count is 0");
        ht_destroy(t);
    }

    /* Count repeated additions without increasing the distinct-key size. */
    {
        ht_t *t = ht_create(10);
        ht_add(t, 7);
        ht_add(t, 7);
        ht_add(t, 7);
        CHECK(ht_count(t, 7) == 3, "key 7 added three times has count 3");
        CHECK(ht_size(t) == 1, "one distinct key has size 1");
        ht_destroy(t);
    }

    /* Count colliding and absent keys and report the resulting chain. */
    {
        ht_t *t = ht_create(10);
        ht_add(t, 5);
        ht_add(t, 15);
        ht_add(t, 5);
        CHECK(ht_count(t, 5) == 2, "key 5 count 2");
        CHECK(ht_count(t, 15) == 1, "key 15 count 1");
        CHECK(ht_count(t, 25) == 0, "key 25 never added has count 0");
        CHECK(ht_size(t) == 2, "two distinct keys have size 2");
        CHECK(ht_longest_chain(t) == 2, "bucket with 5 and 15 has chain length 2");
        ht_destroy(t);
    }

    /* Preserve accurate counts and size across a large set of distinct keys. */
    {
        ht_t *t = ht_create(1000);
        for (int k = 1; k <= 1000; k++) {
            ht_add(t, k);
        }
        int ok = 1;
        for (int k = 1; k <= 1000; k++) {
            if (ht_count(t, k) != 1) {
                ok = 0;
                break;
            }
        }
        CHECK(ok, "keys 1..1000 each counted once");
        CHECK(ht_size(t) == 1000, "size is 1000 after adding 1..1000");
        ht_destroy(t);
    }

    /* Verify the longest chain when 1,000 sequential keys use 10 buckets. */
    {
        ht_t *t = ht_create(10);
        for (int k = 1; k <= 1000; k++) ht_add(t, k);
        CHECK(ht_longest_chain(t) == 100, "Table 2 row 1: longest chain 100");
        ht_destroy(t);
    }

    /* Verify the longest chain when 1,000 sequential keys use 1,000 buckets. */
    {
        ht_t *t = ht_create(1000);
        for (int k = 1; k <= 1000; k++) ht_add(t, k);
        CHECK(ht_longest_chain(t) == 1, "Table 2 row 2: longest chain 1");
        ht_destroy(t);
    }

    /* Verify the longest chain for multiples of 10 across 1,000 buckets. */
    {
        ht_t *t = ht_create(1000);
        for (int k = 10; k <= 10000; k += 10) ht_add(t, k);
        CHECK(ht_longest_chain(t) == 10, "Table 2 row 3: longest chain 10");
        ht_destroy(t);
    }

    /* Verify the longest chain for multiples of 10 across 1,009 buckets. */
    {
        ht_t *t = ht_create(1009);
        for (int k = 10; k <= 10000; k += 10) ht_add(t, k);
        CHECK(ht_longest_chain(t) == 1, "Table 2 row 4: longest chain 1");
        ht_destroy(t);
    }

    /* Ensure null pointers are handled safely by every public operation. */
    {
        ht_destroy(NULL);
        CHECK(1, "ht_destroy(NULL) does nothing");
        CHECK(ht_add(NULL, 1) == -1, "ht_add(NULL) returns -1");
        CHECK(ht_count(NULL, 1) == 0, "ht_count(NULL) returns 0");
        CHECK(ht_size(NULL) == 0, "ht_size(NULL) returns 0");
        CHECK(ht_longest_chain(NULL) == 0, "ht_longest_chain(NULL) returns 0");
    }

    /* Verify size remains distinct-key based after many repeated additions. */
    {
        ht_t *t = ht_create(5);
        for (int k = 0; k < 1000; k++) {
            ht_add(t, k % 50);
        }
        CHECK(ht_size(t) == 50, "50 distinct keys after 1000 adds");
        ht_destroy(t);
        CHECK(1, "destroy full table works");
    }

    if (failures != 0) {
        printf("\n%d test(s) FAILED\n", failures);
        return EXIT_FAILURE;
    }
    printf("\nAll tests passed.\n");
    return EXIT_SUCCESS;
}