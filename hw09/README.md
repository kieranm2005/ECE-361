# Homework 9 — Hash Table ADT (separate chaining)

## How to build and test

- `make` — builds the test binary `test_ht`.
- `make test` — builds and runs the tests (PASS/FAIL per test, nonzero exit on failure).
- `make memcheck` — rebuilds everything with -fsanitize=address, runs tests.
- `make clean` — removes the build artifacts.

## Why Table 2 row 3 gives 10, and why 1009 fixes it

With 1000 buckets, keys like `10, 20, 30, ..., 1000` are all multiples of 10, so they constantly collide in buckets like `0, 10, 20, ...` forming a chain of 10. So, using 1009 buckets scatters them evenly so each key gets it own bucket because 1009 is a prime number that shares no factors with 10, so the longest chain is 1.