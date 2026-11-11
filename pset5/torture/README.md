# Pset 5 torture tests

These tests are ours. Like the tests in `t/`, they are named after the feature
they test. Run one test with `make check-torture/NAME` and all of them with
`make check-torture`; `make check-NAME` runs the matching tests in `t/`,
`tt/`, and `torture/` together.

The `perf` tests check performance as well as correctness, and many use large
files. Tests that pass `-A 10m` to a program limit its memory only on Linux,
so run them in Docker.

All the tests pass with stdio (`IO61=stdio make check-torture`) except
`pipe-902` on Linux: when a signal interrupts a write, glibc’s stdio discards
the data left in its buffer.

The grading server also runs secret torture tests, named `secret-*`. Their
names describe what they test.
